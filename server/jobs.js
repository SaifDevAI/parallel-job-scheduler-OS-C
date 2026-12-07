const fs = require('node:fs');
const sharp = require('sharp');
const path = require('node:path');
const core = require('../build/Release/os_core.node');
const CHUNK = 32 * 1024;
/* Split only after blank lines. This preserves word and paragraph boundaries.
   A paragraph larger than CHUNK stays whole; no JS text counting occurs. */
function split(buffer) {
  const chunks = []; let start = 0, i = CHUNK;
  while (i < buffer.length) {
    if (buffer[i] === 10) {
      let j = i + 1;
      while (j < buffer.length && (buffer[j] === 32 || buffer[j] === 9 || buffer[j] === 13)) j++;
      if (buffer[j] === 10) { chunks.push(buffer.subarray(start, j + 1)); start = j + 1; i = start + CHUNK; continue; }
    }
    i++;
  }
  if (start < buffer.length || !chunks.length) chunks.push(buffer.subarray(start));
  return chunks;
}
async function prepare(job) {
  if (job.type === 'text') job.chunks = split(await fs.promises.readFile(job.path));
  else {
    const meta = await sharp(job.path).metadata();
    if (!['jpeg', 'png'].includes(meta.format)) throw new Error('Only JPG and PNG images are supported');
    job.chunks = [null];
  }
}
function combine(partials, keyword) {
  const result = { words: 0, chars: 0, sentences: 0, paragraphs: 0 };
  const words = new Map();
  for (const part of partials) {
    for (const key of Object.keys(result)) result[key] += part[key];
    for (const item of part.topWords) words.set(item.word, (words.get(item.word) || 0) + item.count);
  }
  result.topWords = [...words].map(([word, count]) => ({ word, count }))
    .sort((a, b) => b.count - a.count || a.word.localeCompare(b.word)).slice(0, 10);
  result.keyword = keyword;
  result.keywordCount = words.get(keyword.toLowerCase()) || 0;
  return result;
}
async function execute(message) {
  if (message.type === 'text') {
    const results = await Promise.all(message.buffers.map(buffer => core.analyzeChunk(buffer)));
    return { partials: results };
  }
  const meta = await sharp(message.path).metadata();
  const output = path.join(path.dirname(message.path), message.id + '-compressed.' + (meta.format === 'png' ? 'png' : 'jpg'));
  let image = sharp(message.path);
  image = meta.format === 'png' ? image.png({ quality: message.quality, compressionLevel: 9 }) : image.jpeg({ quality: message.quality });
  await image.toFile(output);
  return { output, compressedSize: (await fs.promises.stat(output)).size };
}
module.exports = { prepare, combine, execute, split };
