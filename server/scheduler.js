const core = require('../build/Release/os_core.node');
const queue = require('./queue');
const { combine } = require('./jobs');
const QUANTUM = 2;
const history = [];
const workers = new Map();
let active = false, cursor = 0, batchId = 0, paceMs = 1000, stopping = false;
let currentTurn = null;
let planning = false, comparisonCache = null;
function state() {
  return { active: active || planning || queue.ready.length > 0, batchId, paceMs, currentTurn,
    stagedCount: queue.jobs.filter(job => job.status === 'staged').length };
}
function release(pace = 1000) {
  if (![0, 1000, 2000].includes(pace)) throw new Error('Choose instant, 1 second, or 2 second pacing');
  if (active || planning || queue.ready.length) throw new Error('Wait for the current batch to finish');
  const staged = queue.jobs.filter(job => job.status === 'staged');
  if (!staged.length) throw new Error('Add at least one job before releasing a batch');
  paceMs = pace; batchId++; comparisonCache = null;
  const releasedAt = Date.now();
  for (const job of staged) {
    job.status = 'queued'; job.batchId = batchId; job.releasedAt = releasedAt;
    queue.ready.push(job);
  }
  dispatch();
  return { batchId, releasedAt, ids: staged.map(job => job.id), paceMs };
}
function finish(slot, message) {
  clearTimeout(slot.timer); slot.timer = null;
  const job = slot.job;
  if (message.error) { job.error = message.error; job.status = 'done'; }
  else {
    job.next += slot.count;
    if (job.type === 'text') job.partials.push(...message.result.partials);
    else { job.output = message.result.output; job.result = {
      originalSize: job.originalSize, compressedSize: message.result.compressedSize,
      download: '/api/jobs/' + job.id + '/download' }; }
    if (job.next === job.chunks.length) {
      job.status = 'done';
      if (job.type === 'text') job.result = combine(job.partials, job.keyword);
    } else { job.status = 'queued'; queue.ready.push(job); }
  }
  slot.turn.phase = message.error ? 'failed' : 'complete';
  slot.turn.finishedAt = Date.now();
  slot.busy = false; slot.job = null; slot.pending = null;
  active = false; currentTurn = null;
  if (job.status === 'done') { job.finished = Date.now(); job.chunks = []; job.partials = []; }
  dispatch();
}
function register(worker) {
  workers.set(worker.id, { worker, busy: false });
  worker.on('message', message => {
    const slot = workers.get(worker.id);
    if (!slot || stopping) return;
    if (message.kind === 'ready') { slot.ready = true; dispatch(); return; }
    if (message.kind !== 'result' || !slot.job || slot.job.id !== message.id || slot.pending) return;
    // Work is real and already complete. Only the presentation of this turn is held.
    slot.pending = message; slot.turn.phase = 'reviewing'; slot.turn.workFinishedAt = Date.now();
    const remaining = Math.max(0, paceMs - (Date.now() - slot.turn.startedAt));
    if (remaining) slot.timer = setTimeout(() => finish(slot, message), remaining);
    else finish(slot, message);
  });
  worker.on('exit', () => {
    const slot = workers.get(worker.id);
    workers.delete(worker.id);
    if (!slot) return;
    clearTimeout(slot.timer);
    if (slot.job && !stopping) {
      if (slot.pending) { finish(slot, slot.pending); return; }
      slot.turn.phase = 'interrupted'; slot.turn.finishedAt = Date.now();
      slot.job.status = 'queued'; queue.ready.unshift(slot.job);
      active = false; currentTurn = null;
    }
    dispatch();
  });
}
async function dispatch() {
  // Reserve planning before yielding so no second dispatch can pick the same job.
  if (stopping || active || planning || !queue.ready.length) return;
  if (![...workers.values()].some(slot => slot.ready && !slot.busy)) return;
  planning = true;
  let selectedSlot = null;
  try {
    const plan = await core.schedule.async(queue.ready.map(job => ({ burst: job.chunks.length - job.next })), 'RR', QUANTUM);
    if (stopping) return;
    const slots = [...workers.values()].filter(slot => slot.ready && !slot.busy);
    if (!slots.length) return;
    const job = queue.ready.splice(plan.order[0], 1)[0];
    const slot = slots[cursor++ % slots.length];
    selectedSlot = slot;
    active = true; slot.busy = true; slot.job = job; slot.count = plan.firstTurn;
    job.status = 'running'; job.pid = slot.worker.process.pid;
    if (!job.pids.includes(job.pid)) job.pids.push(job.pid);
    slot.turn = { id: job.id, batchId: job.batchId, pid: job.pid,
      startChunk: job.next, chunks: slot.count, startedAt: Date.now(), phase: 'processing' };
    currentTurn = slot.turn; history.push(slot.turn);
    if (history.length > 10000) history.shift();
    slot.worker.send({ kind: 'run', id: job.id, type: job.type, path: job.path, quality: job.quality,
      buffers: job.type === 'text' ? job.chunks.slice(job.next, job.next + slot.count) : [] });
  } catch (error) {
    // Validated jobs should schedule successfully; report a failure rather than hang.
    if (selectedSlot && selectedSlot.job) {
      const job = selectedSlot.job;
      selectedSlot.turn.phase = 'interrupted'; selectedSlot.turn.finishedAt = Date.now();
      selectedSlot.job = null; selectedSlot.busy = false; selectedSlot.ready = false;
      active = false; currentTurn = null; job.status = 'queued'; queue.ready.unshift(job);
      selectedSlot.worker.kill();
    } else {
      const job = queue.ready.shift();
      if (job) { job.status = 'done'; job.error = error.message; job.finished = Date.now(); }
    }
  } finally {
    planning = false;
    if (!stopping && !active && [...workers.values()].some(slot => slot.ready && !slot.busy)) dispatch();
  }
}
async function comparison() {
  const currentBatch = batchId;
  if (!comparisonCache) {
    const jobs = queue.jobs.filter(job => job.batchId === currentBatch && job.status !== 'staged');
    if (!jobs.length) return {};
    const input = jobs.map(job => ({ burst: job.estimatedBurst, nonPreemptive: job.type === 'image' }));
    // The released workload never changes. Cache its three asynchronous comparisons.
    comparisonCache = Promise.all(['FCFS', 'SJF', 'RR'].map(async algorithm => {
      const table = await core.schedule.async(input, algorithm, QUANTUM);
      table.jobs.forEach((row, i) => { row.id = jobs[i].id; });
      table.order = table.order.map(i => jobs[i].id);
      return [algorithm, table];
    })).then(entries => Object.fromEntries(entries));
  }
  const pending = comparisonCache;
  try {
    const tables = await pending;
    return currentBatch === batchId ? tables : comparison();
  } catch (error) {
    if (comparisonCache === pending) comparisonCache = null;
    throw error;
  }
}
function shutdown() {
  stopping = true;
  for (const slot of workers.values()) clearTimeout(slot.timer);
}
module.exports = { register, dispatch, comparison, history, workers, QUANTUM, state, release, shutdown };
