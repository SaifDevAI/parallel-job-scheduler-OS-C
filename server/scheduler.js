const core = require('../build/Release/os_core.node');
const queue = require('./queue');
const { combine } = require('./jobs');
const QUANTUM = 2;
const history = [];
const workers = new Map();
let active = false, cursor = 0, batchId = 0, paceMs = 1000, stopping = false;
let currentTurn = null;
function state() {
  return { active, batchId, paceMs, currentTurn,
    stagedCount: queue.jobs.filter(job => job.status === 'staged').length };
}
function release(pace = 1000) {
  if (![0, 1000, 2000].includes(pace)) throw new Error('Choose instant, 1 second, or 2 second pacing');
  if (active || queue.ready.length) throw new Error('Wait for the current batch to finish');
  const staged = queue.jobs.filter(job => job.status === 'staged');
  if (!staged.length) throw new Error('Add at least one job before releasing a batch');
  paceMs = pace; batchId++;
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
function dispatch() {
  // A single turn preserves RR order. Its text chunks execute in parallel in C.
  if (stopping || active || !queue.ready.length) return;
  const slots = [...workers.values()].filter(slot => slot.ready && !slot.busy);
  if (!slots.length) return;
  const plan = core.schedule(queue.ready.map(job => ({ burst: job.chunks.length - job.next })), 'RR', QUANTUM);
  const job = queue.ready.splice(plan.order[0], 1)[0];
  const slot = slots[cursor++ % slots.length];
  active = true; slot.busy = true; slot.job = job; slot.count = plan.firstTurn;
  job.status = 'running'; job.pid = slot.worker.process.pid;
  if (!job.pids.includes(job.pid)) job.pids.push(job.pid);
  slot.turn = { id: job.id, batchId: job.batchId, pid: job.pid,
    startChunk: job.next, chunks: slot.count, startedAt: Date.now(), phase: 'processing' };
  currentTurn = slot.turn; history.push(slot.turn);
  if (history.length > 10000) history.shift();
  slot.worker.send({ kind: 'run', id: job.id, type: job.type, path: job.path, quality: job.quality,
    buffers: job.type === 'text' ? job.chunks.slice(job.next, job.next + slot.count) : [] });
}
function comparison() {
  const jobs = queue.jobs.filter(job => job.batchId === batchId && job.status !== 'staged');
  if (!jobs.length) return {};
  const input = jobs.map(job => ({ burst: job.totalBurst }));
  const tables = {};
  for (const algorithm of ['FCFS', 'SJF', 'RR']) {
    const table = core.schedule(input, algorithm, QUANTUM);
    table.jobs.forEach((row, i) => { row.id = jobs[i].id; });
    table.order = table.order.map(i => jobs[i].id); tables[algorithm] = table;
  }
  return tables;
}
function shutdown() {
  stopping = true;
  for (const slot of workers.values()) clearTimeout(slot.timer);
}
module.exports = { register, dispatch, comparison, history, workers, QUANTUM, state, release, shutdown };
