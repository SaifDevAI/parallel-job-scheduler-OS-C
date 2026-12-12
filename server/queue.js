let nextId = 1;
const jobs = [];
const ready = [];
function add(type, file, options) {
  const job = { id: nextId++, type, status: 'staged', pid: null, pids: [],
    name: file.originalname, path: file.path, originalSize: file.size,
    quality: options.quality, keyword: options.keyword,
    estimatedBurst: options.estimatedBurst, estimateSource: options.estimateSource, created: Date.now(),
    chunks: [], next: 0, partials: [], error: null };
  jobs.push(job);
  return job;
}
function publicJob(job) {
  const { path, output, chunks, partials, ...view } = job;
  return { ...view, processedChunks: job.next, totalChunks: job.totalBurst || job.chunks.length };
}
module.exports = { jobs, ready, add, publicJob };
