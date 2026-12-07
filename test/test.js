const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const os = require('node:os');
const { spawn } = require('node:child_process');
const sharp = require('sharp');
const core = require('../build/Release/os_core.node');
const { split, combine } = require('../server/jobs');
const base = 'http://127.0.0.1:3107';
const delay = ms => new Promise(resolve => setTimeout(resolve, ms));
let server;
async function state() { const r = await fetch(base + '/api/jobs'); assert.equal(r.status, 200); return r.json(); }
async function waitFor(fn, timeout = 60000) { const end = Date.now() + timeout; while (Date.now() < end) { const value = await fn(); if (value) return value; await delay(100); } throw new Error('Timed out'); }
async function upload(buffer, name, type, extra = {}) {
  const form = new FormData(); form.set('file', new Blob([buffer]), name); form.set('type', type);
  for (const [k, v] of Object.entries(extra)) form.set(k, v);
  const response = await fetch(base + '/api/jobs', { method: 'POST', body: form });
  const result = await response.json(); assert.equal(response.status, 202, JSON.stringify(result)); return result;
}
async function release(paceMs = 0) {
  const response = await fetch(base + '/api/batches/release', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ paceMs }) });
  const result = await response.json(); assert.equal(response.status, 200, JSON.stringify(result)); return result;
}
async function done(id) { return waitFor(async () => { const job = (await state()).jobs.find(j => j.id === id); if (job?.error) throw new Error(job.error); return job?.status === 'done' && job; }); }
async function main() {
  // Hand count: 5 words; 28 ASCII characters, including 3 newlines; 2 sentences; 2 paragraphs.
  const sample = fs.readFileSync(path.join(__dirname, 'sample.txt'));
  assert.equal(sample.length, 28);
  const count = await core.analyzeChunk(sample);
  for (const [key, value] of Object.entries({ words: 5, chars: 28, sentences: 2, paragraphs: 2 })) assert.equal(count[key], value, key);
  for (let i = 0; i < 10; i++) assert.equal((await core.mutexDemo()).safe, 200);
  for (let i = 0; i < 5; i++) { const max = await core.semaphoreDemo(); assert.ok(max >= 1 && max <= 3); }
  const jobs = [6, 2, 4, 3].map(burst => ({ burst }));
  const sjf = core.schedule(jobs, 'SJF'), fcfs = core.schedule(jobs, 'FCFS');
  assert.deepEqual(sjf.order, [1, 3, 2, 0]); assert.equal(sjf.averageWT, 4); assert.equal(fcfs.averageWT, 6.5);
  assert.deepEqual(sjf.order.map(i => sjf.jobs[i].waiting), [0, 2, 5, 9]);
  assert.deepEqual(core.schedule([{burst:5},{burst:1},{burst:3}], 'RR', 2).order, [0,1,2,0,2,0]);
  assert.deepEqual(core.schedule([{arrival:3,burst:2},{arrival:0,burst:4}], 'FCFS').jobs.map(j => j.waiting), [1,0]);
  assert.deepEqual(core.detectDeadlock([[1,0],[0,1]], [[0,1],[1,0]], [1,1]), { deadlocked:[0,1], message:'Deadlock detected' });
  assert.equal(core.detectDeadlock([[1,0],[0,1]], [[0,0],[1,0]], [1,1]).message, 'No Deadlock possible');
  assert.throws(() => core.detectDeadlock([[2]], [[0]], [1]));
  const big = Buffer.from(('Alpha beta.\n\n').repeat(15000));
  const parts = split(big); assert.ok(parts.length > 2);
  for (const expected of [6,2,4,3]) assert.equal(split(fs.readFileSync(path.join(__dirname, 'scheduling', expected + '-chunks.txt'))).length, expected);
  assert.deepEqual(core.schedule(Array.from({length:7}, () => ({burst:1})), 'RR', 2).jobs.map(job => job.waiting), [0,1,2,3,4,5,6]);
  assert.equal(core.schedule(jobs, 'RR', 2).averageWT, 7.25);
  const whole = await core.analyzeChunk(big), combined = combine(await Promise.all(parts.map(b => core.analyzeChunk(b))), 'alpha');
  for (const key of ['words','chars','sentences','paragraphs']) assert.equal(combined[key], whole[key], key + ' across chunks');
  assert.equal(combined.keywordCount, 15000);
  console.log('PASS C counts, pool, mutex, semaphores, scheduling, deadlock, chunk boundaries');
  server = spawn(process.execPath, ['server/index.js'], { cwd: path.join(__dirname, '..'), env: { ...process.env, PORT: '3107' }, stdio: ['ignore','pipe','pipe'] });
  let log = ''; server.stdout.on('data', b => { log = (log + b).slice(-12000); }); server.stderr.on('data', b => { log = (log + b).slice(-12000); });
  server.on('exit', code => { if (code && code !== 0) console.error(log); });
  await waitFor(async () => { try { const s = await state(); return s.workers.length === os.cpus().length && s.workers.every(w => w.ready); } catch { return false; } });
  const page = await fetch(base); assert.equal(page.status, 200); assert.match(await page.text(), /Parallel Job Processing/);
  const first = await upload(sample, 'sample.txt', 'text', { keyword:'hello' });
  const second = await upload(sample, 'second.txt', 'text');
  await delay(300);
  const staged = await state();
  assert.ok(staged.jobs.every(job => job.status === 'staged' && job.pid === null));
  assert.equal(staged.history.length, 0); assert.deepEqual(staged.comparison, {});
  const released = await release(1000);
  assert.deepEqual(released.ids, [first.id, second.id]);
  await waitFor(async () => (await state()).batch.currentTurn?.phase === 'reviewing');
  const nextBatch = await upload(sample, 'next-batch.txt', 'text');
  assert.equal(nextBatch.status, 'staged');
  assert.equal((await fetch(base + '/api/batches/release', { method:'POST', headers:{'Content-Type':'application/json'}, body:'{"paceMs":0}' })).status, 409);
  const text = await done(first.id);
  const secondDone = await done(second.id);
  const paced = await state();
  assert.equal(paced.jobs.find(j => j.id === nextBatch.id).status, 'staged');
  assert.equal(text.releasedAt, secondDone.releasedAt);
  assert.equal(text.batchId, secondDone.batchId);
  assert.ok(secondDone.finished - released.releasedAt >= 1950);
  assert.ok(paced.history.slice(0,2).every(turn => turn.phase === 'complete' && turn.workFinishedAt <= turn.finishedAt));
  assert.equal(paced.comparison.RR.jobs.length, 2);
  await release(); await done(nextBatch.id);
  console.log('PASS staging holds jobs, atomic release, paced turns, next-batch isolation, duplicate release guard');
  for (const key of ['words','chars','sentences','paragraphs']) assert.equal(text.result[key], count[key]);
  assert.equal(text.result.keywordCount, 2);
  if (os.cpus().length > 1) assert.notEqual(text.pid, secondDone.pid);
  const image = await sharp({ create: { width:800, height:600, channels:3, background:{r:20,g:100,b:200} } }).jpeg({ quality:100 }).toBuffer();
  const imageJob = await upload(image, 'sample.jpg', 'image', { quality:'35' });
  await release();
  const compressed = await done(imageJob.id); assert.ok(compressed.result.compressedSize < image.length);
  const download = await fetch(base + compressed.result.download); assert.equal(download.status, 200);
  const output = Buffer.from(await download.arrayBuffer()); assert.equal(output.length, compressed.result.compressedSize); assert.equal((await sharp(output).metadata()).format, 'jpeg');
  // Multiple long jobs exercise actual RR re-queueing, rather than only its C simulation.
  const long = Buffer.from(('one two three.\n\n').repeat(100000));
  const batch = [await upload(long,'a.txt','text'), await upload(image,'middle.jpg','image'), await upload(long,'b.txt','text')];
  const mixed = await release();
  await Promise.all(batch.map(j => done(j.id)));
  const snapshot = await state();
  assert.deepEqual(snapshot.history.filter(turn => turn.batchId === mixed.batchId).slice(0,3).map(turn => turn.id), batch.map(job => job.id));
  for (const job of batch.filter(job => job.type === 'text')) { const turns = snapshot.history.filter(t => t.id === job.id); assert.ok(turns.length > 1); assert.ok(turns.every(t => t.chunks <= 2)); }
  const relevant = snapshot.history.filter(turn => turn.batchId === mixed.batchId);
  assert.equal(relevant.filter(turn => turn.id === batch[1].id).length, 1);
  assert.ok(relevant.every(turn => turn.chunks <= 2));
  assert.equal((await fetch(base + '/api/batches/release', { method:'POST', headers:{'Content-Type':'application/json'}, body:'{}' })).status, 400);
  assert.equal(snapshot.workerCount, os.cpus().length);
  const oldPid = snapshot.workers[0].pid; process.kill(oldPid, 'SIGKILL');
  await waitFor(async () => { const s = await state(); return s.workers.length === os.cpus().length && s.workers.every(w => w.ready) && !s.workers.some(w => w.pid === oldPid); });
  const afterRestart = await upload(sample,'restart.txt','text'); await release(); await done(afterRestart.id);
  const invalid = new FormData(); invalid.set('file', new Blob(['bad']), 'bad.jpg'); invalid.set('type','image');
  assert.equal((await fetch(base + '/api/jobs', { method:'POST', body:invalid })).status, 400);
  console.log('PASS dashboard, API text counts, separate PIDs, image sizes/download, real RR, worker restart, invalid image');
}
main().catch(error => { console.error(error); process.exitCode = 1; }).finally(async () => {
  if (server && server.exitCode === null) { server.kill('SIGTERM'); await Promise.race([new Promise(resolve => server.once('exit',resolve)), delay(5000).then(() => { if (server.exitCode === null) server.kill('SIGKILL'); })]); }
});
