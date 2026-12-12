const cluster = require('node:cluster');
const os = require('node:os');
const fs = require('node:fs');
const path = require('node:path');
const { execute, prepare } = require('./jobs');
if (cluster.isPrimary) {
  const express = require('express');
  const multer = require('multer');
  const queue = require('./queue');
  const scheduler = require('./scheduler');
  const core = require('../build/Release/os_core.node');
  const app = express();
  const uploads = path.join(__dirname, '..', 'uploads');
  fs.mkdirSync(uploads, { recursive: true });
  const upload = multer({ dest: uploads, limits: { fileSize: 16 * 1024 * 1024, files: 1 } });
  const workerCount = os.cpus().length;
  cluster.setupPrimary({ serialization: 'advanced' });
  function fork() { scheduler.register(cluster.fork()); }
  for (let i = 0; i < workerCount; i++) fork();
  let stopping = false;
  cluster.on('exit', () => { if (!stopping) fork(); });
  app.use(express.json({ limit: '64kb' }));
  app.use(express.static(path.join(__dirname, '..', 'client')));
  app.get('/api/jobs', async (req, res, next) => {
    try {
      const comparison = await scheduler.comparison();
      res.json({ jobs: queue.jobs.map(queue.publicJob), workers: [...scheduler.workers.values()].map(s => ({ pid: s.worker.process.pid, ready: !!s.ready })),
      workerCount, batch: scheduler.state(), quantum: scheduler.QUANTUM, history: scheduler.history, comparison });
    } catch (error) { next(error); }
  });
  app.post('/api/jobs', upload.single('file'), async (req, res, next) => {
    try {
      if (!req.file) throw new Error('Choose a file');
      if (queue.jobs.length >= 256) throw new Error('Lab session limit is 256 jobs; restart to clear');
      const type = req.body.type;
      const ext = path.extname(req.file.originalname).toLowerCase();
      if (!['text', 'image'].includes(type) || (type === 'text' ? ext !== '.txt' : !['.jpg', '.jpeg', '.png'].includes(ext))) throw new Error('Choose a TXT file for text or JPG/PNG for image');
      const quality = req.body.quality === undefined ? 70 : Number(req.body.quality);
      if (!Number.isInteger(quality) || quality < 1 || quality > 100) throw new Error('Quality must be 1–100');
      const keyword = String(req.body.keyword || '').trim().toLowerCase();
      if (keyword && !/^[a-z0-9]+$/.test(keyword)) throw new Error('Keyword must be one ASCII word');
      const rawEstimate = req.body.estimatedBurst;
      const estimate = rawEstimate === undefined || String(rawEstimate).trim() === '' ? null : Number(rawEstimate);
      if (estimate !== null && (!Number.isInteger(estimate) || estimate < 1 || estimate > 10000))
        throw new Error('Estimated burst must be a whole number from 1 to 10000');
      // Prepare before publishing so invalid images never enter the job list.
      const draft = { type, path: req.file.path, chunks: [] };
      await prepare(draft);
      if (draft.chunks.length > 1000) throw new Error('Too many chunks');
      if (queue.jobs.length >= 256 || queue.jobs.reduce((sum, job) => sum + job.totalBurst, 0) + draft.chunks.length > 90000) throw new Error('Lab schedule capacity reached; restart to clear');
      const estimatedBurst = estimate === null ? draft.chunks.length : estimate;
      if (queue.jobs.reduce((sum, job) => sum + job.estimatedBurst, 0) + estimatedBurst > 90000)
        throw new Error('Estimated workload capacity reached; restart to clear');
      const job = queue.add(type, req.file, { quality, keyword, estimatedBurst, estimateSource: estimate === null ? 'default' : 'manual' });
      job.chunks = draft.chunks; job.totalBurst = job.chunks.length;
      res.status(202).json(queue.publicJob(job));
    } catch (error) { if (req.file) await fs.promises.unlink(req.file.path).catch(() => {}); next(error); }
  });
  app.post('/api/batches/release', (req, res) => {
    try { res.json(scheduler.release(req.body.paceMs === undefined ? 1000 : req.body.paceMs)); }
    catch (error) { res.status(scheduler.state().active ? 409 : 400).json({ error: error.message }); }
  });
  app.get('/api/jobs/:id/download', (req, res) => {
    const job = queue.jobs.find(j => j.id === Number(req.params.id));
    if (!job || job.status !== 'done' || !job.output) return res.status(404).json({ error: 'Image not ready' });
    res.download(job.output, path.basename(job.output));
  });
  app.post('/api/demos/:name', async (req, res, next) => {
    try {
      let value;
      if (req.params.name === 'mutex') value = await core.mutexDemo();
      else if (req.params.name === 'semaphore') value = { maxPrinters: await core.semaphoreDemo() };
      else if (req.params.name === 'deadlock') value = await core.detectDeadlock.async(req.body.alloc, req.body.request, req.body.total);
      else if (req.params.name === 'schedule') value = await core.schedule.async(req.body.jobs, req.body.algorithm, req.body.quantum === undefined ? 2 : req.body.quantum);
      else return res.status(404).json({ error: 'Unknown demo' });
      res.json(value);
    } catch (error) { next(error); }
  });
  app.use((error, req, res, next) => { res.status(400).json({ error: error.message }); });
  const server = app.listen(Number(process.env.PORT || 3000), process.env.HOST || '127.0.0.1', () => console.log('Dashboard: http://localhost:' + server.address().port));
  function stop() { if (stopping) return; stopping = true; scheduler.shutdown(); server.close(); for (const slot of scheduler.workers.values()) slot.worker.kill(); setTimeout(() => process.exit(0), 300).unref(); }
  process.on('SIGTERM', stop); process.on('SIGINT', stop);
} else {
  process.on('message', async message => {
    if (message.kind !== 'run') return;
    try { process.send({ kind: 'result', id: message.id, result: await execute(message) }); }
    catch (error) { process.send({ kind: 'result', id: message.id, error: error.message }); }
  });
  process.send({ kind: 'ready' });
}
