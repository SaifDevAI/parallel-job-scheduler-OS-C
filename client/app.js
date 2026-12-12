const $ = id => document.getElementById(id);
function element(tag, text, className) {
  const node = document.createElement(tag);
  if (text !== undefined) node.textContent = text;
  if (className) node.className = className;
  return node;
}
let previousState = '';
let releasing = false;
let latestBatch = null;
function updateFile() {
  const file = $('file').files[0];
  const image = $('type').value === 'image';
  $('file-name').textContent = file ? file.name : 'Choose a file to process';
  $('file-hint').textContent = file ? (file.size / 1024).toFixed(1) + ' KB · ready to submit' : (image ? 'JPG or PNG' : 'TXT file') + ' · up to 16 MB';
}
$('file').onchange = updateFile;
$('type').onchange = () => {
  const image = $('type').value === 'image';
  $('file').accept = image ? '.jpg,.jpeg,.png' : '.txt';
  $('file').value = '';
  $('keyword-label').hidden = image;
  $('keyword-label').querySelector('input').disabled = image;
  $('quality-label').hidden = !image;
  $('processing-note').textContent = image ? 'Choose a quality level, compare file sizes, then download your compressed image.' : 'Words, characters, sentences, paragraphs. Plus frequent words and keyword matches.';
  updateFile();
};
$('submit').onsubmit = async event => {
  event.preventDefault();
  const button = event.target.querySelector('button'); button.disabled = true;
  $('message').textContent = 'Submitting your file…';
  try {
    const response = await fetch('/api/jobs', { method: 'POST', body: new FormData(event.target) });
    const data = await response.json(); if (!response.ok) throw new Error(data.error);
    $('message').textContent = 'Job J' + data.id + ' staged. Release the batch when you are ready.';
    await refresh();
  } catch (error) { $('message').textContent = error.message; }
  finally { button.disabled = false; }
};
function renderResult(job, cell) {
  if (job.error) { cell.textContent = 'Failed: ' + job.error; return; }
  if (job.status === 'staged') { cell.textContent = 'Waiting for batch release'; return; }
  if (!job.result) {
    cell.textContent = job.processedChunks + ' / ' + job.totalChunks + ' chunks processed';
    const progress = element('div', undefined, 'job-progress'), fill = element('span');
    fill.style.width = (job.totalChunks ? job.processedChunks / job.totalChunks * 100 : 0) + '%'; progress.append(fill); cell.append(progress); return;
  }
  const r = job.result;
  if (job.type === 'text') {
    cell.append(element('div', r.words.toLocaleString() + ' words · ' + r.chars.toLocaleString() + ' characters'));
    cell.append(element('small', r.sentences + ' sentences · ' + r.paragraphs + ' paragraphs'));
    cell.append(element('small', 'Frequent: ' + r.topWords.map(w => w.word + ' (' + w.count + ')').join(', ')));
    if (r.keyword) cell.append(element('small', 'Keyword “' + r.keyword + '”: ' + r.keywordCount));
  } else {
    cell.append(element('div', (r.originalSize / 1024).toFixed(1) + ' → ' + (r.compressedSize / 1024).toFixed(1) + ' KB'));
    const link = element('a', 'Download image ↗'); link.href = r.download; cell.append(link);
  }
}
function icon(name) {
  const svg = document.createElementNS('http://www.w3.org/2000/svg', 'svg');
  const use = document.createElementNS('http://www.w3.org/2000/svg', 'use');
  use.setAttribute('href', '#i-' + name); svg.setAttribute('aria-hidden', 'true'); svg.append(use); return svg;
}
function renderMonitor(data) {
  const turn = data.batch.currentTurn;
  $('sidebar-status').textContent = data.workers.filter(worker => worker.ready).length + ' workers online';
  $('nav-job-count').textContent = data.jobs.filter(job => job.status !== 'done').length;
  $('monitor-state').textContent = turn ? turn.phase === 'reviewing' ? 'DISPLAY HOLD' : 'PROCESSING' : data.batch.active ? 'QUEUED' : data.batch.batchId ? 'COMPLETE' : 'STANDBY';
  const jobs = data.jobs.filter(job => job.batchId === data.batch.batchId && job.status !== 'staged');
  const total = jobs.reduce((sum, job) => sum + job.totalChunks, 0);
  const completed = jobs.reduce((sum, job) => sum + job.processedChunks, 0);
  const percent = total ? Math.round(completed / total * 100) : 0;
  $('progress-label').textContent = total ? completed + ' / ' + total + ' chunks completed' : 'No released batch';
  $('progress-value').textContent = percent + '%'; $('batch-progress-bar').style.width = percent + '%';
  $('pool-state').textContent = turn ? 'PID ' + turn.pid + ' · turn selected' : 'Ready for your workload';
  $('worker-grid').replaceChildren();
  for (const worker of data.workers) {
    const selected = turn?.pid === worker.pid;
    const tile = element('div', undefined, 'worker-tile' + (selected ? ' is-working' : '') + (!worker.ready ? ' is-offline' : ''));
    tile.title = 'PID ' + worker.pid + (selected ? turn.phase === 'reviewing' ? ' · result ready, display hold' : ' · processing' : worker.ready ? ' · ready' : ' · starting');
    tile.setAttribute('aria-label', tile.title); tile.append(element('span'), document.createTextNode('#' + worker.pid)); $('worker-grid').append(tile);
  }
}
function renderComparisons(tables) {
  $('comparison').replaceChildren();
  for (const name of ['FCFS', 'SJF', 'RR']) {
    const table = tables[name];
    const card = element('article', undefined, 'comparison-card' + (name === 'RR' ? ' is-rr' : ''));
    const header = element('header'); header.append(element('h3', name));
    const average = element('span'); average.append(element('strong', table ? table.averageWT.toFixed(2) : '—'), document.createTextNode('AVG WT')); header.append(average); card.append(header);
    card.append(element('p', {FCFS:'First come, first served',SJF:'Shortest job first',RR:'Round Robin · quantum 2'}[name], 'algorithm-description'));
    if (table) {
      const wrap = element('div', undefined, 'table-wrap'), t = element('table');
      const head = element('thead'), titles = element('tr');
      for (const title of ['JOB', 'EST. BURST', 'WAIT', 'TURNAROUND']) titles.append(element('th', title));
      head.append(titles); t.append(head); const body = element('tbody');
      for (const job of table.jobs) {
        const row = element('tr');
        for (const value of ['J' + job.id + (job.nonPreemptive ? ' · NP' : ''), job.burst, job.waiting, job.turnaround]) row.append(element('td', value));
        body.append(row);
      }
      t.append(body); wrap.append(t); card.append(wrap);
    } else card.append(element('p', 'Release a batch to compare its schedules.', 'empty-comparison'));
    if (table) card.append(element('div', 'Model: ' + table.order.slice(0, 24).map(id => 'J' + id).join(' → ') + (table.order.length > 24 ? ' …' : ''), 'algorithm-order'));
    $('comparison').append(card);
  }
  let explanation = document.querySelector('#comparison-explanation');
  if (!explanation) { explanation = element('p', undefined, 'comparison-explanation'); explanation.id = 'comparison-explanation'; $('comparison').after(explanation); }
  const rows = tables.FCFS?.jobs;
  if (!rows?.length) explanation.textContent = 'FCFS follows release order. SJF picks the shortest job first. RR rotates text estimates after 2 time units; images are non-preemptive. Release a batch to compare estimates.';
  else {
    const sameBursts = rows.every(job => job.burst === rows[0].burst);
    const sameWaits = ['SJF', 'RR'].every(name => tables[name].jobs.every((job, i) => job.waiting === rows[i].waiting));
    if (sameBursts && rows[0].burst <= 2) explanation.textContent = 'Why are these equal? All ' + rows.length + ' jobs have burst ' + rows[0].burst + '. SJF breaks equal-burst ties in release order, and every estimate fits within RR’s 2-unit quantum. All three therefore follow the same order.';
    else if (sameWaits) explanation.textContent = 'These waiting times match for this workload. Their burst ordering, quantum and non-preemptive image rules produce the same waits. Different algorithms do not guarantee different results for every input.';
    else explanation.textContent = 'FCFS follows release order; SJF selects the smallest burst; RR rotates estimated text workloads after 2 time units; images always finish their full estimate. Waiting = turnaround − estimated burst. These are simulated time units, not measured milliseconds.';
    explanation.append(element('small', 'Enter a different estimated burst for each staged job to compare workloads. Blank estimates default to text chunk count or 1 for an image. NP marks a non-preemptive image. Presentation delays are excluded.'));
  }
}
async function refresh() {
  const response = await fetch('/api/jobs'); if (!response.ok) throw new Error('Could not load jobs');
  const data = await response.json();
  const ready = data.workers.filter(w => w.ready).length;
  $('workers').textContent = ready + ' of ' + data.workerCount + ' workers ready · PIDs ' + data.workers.map(w => w.pid).join(' / ');
  const signature = JSON.stringify(data);
  if (signature === previousState) return;
  previousState = signature;
  $('total-count').textContent = data.jobs.length;
  $('queued-count').textContent = data.jobs.filter(j => ['staged', 'queued'].includes(j.status)).length;
  renderBatch(data.batch);
  renderMonitor(data);
  $('done-count').textContent = data.jobs.filter(j => j.status === 'done' && !j.error).length;
  $('worker-count').textContent = ready.toString().padStart(2, '0');
  $('worker-summary').textContent = ready + ' of ' + data.workerCount + ' ready';
  $('jobs').replaceChildren(); $('empty-jobs').hidden = data.jobs.length > 0;
  for (const job of data.jobs) {
    const selected = data.batch.currentTurn?.id === job.id;
    const row = element('tr', undefined, selected ? 'is-current' : '');
    const first = element('td'), file = element('div', undefined, 'job-file');
    const fileIcon = element('span', undefined, 'file-icon'); fileIcon.append(icon('file'));
    const info = element('div', undefined, 'file-info'); info.append(element('strong', job.name), element('small', 'J' + job.id + ' · ' + (job.type === 'text' ? 'TXT' : 'IMAGE') + ' · Est BT ' + job.estimatedBurst + ' · ' + job.totalChunks + ' chunk' + (job.totalChunks === 1 ? '' : 's')));
    file.append(fileIcon, info); first.append(file); row.append(first);
    const reviewing = data.batch.currentTurn?.id === job.id && data.batch.currentTurn.phase === 'reviewing';
    const status = element('td'); status.append(element('span', job.error ? 'failed' : reviewing ? 'turn complete' : job.status, 'status-pill status-' + (job.error ? 'error' : job.status))); row.append(status);
    row.append(element('td', job.pid ? '#' + job.pid : '—', 'pid'));
    const result = element('td'); renderResult(job, result); row.append(result); $('jobs').append(row);
  }
  $('history').replaceChildren();
  const turns = data.history.filter(turn => turn.batchId === data.batch.batchId).slice(-40);
  if (!turns.length) $('history').append(element('span', 'Waiting for the first turn…', 'timeline-empty'));
  turns.forEach((turn, i) => {
    if (i) $('history').append(element('span', '→', 'turn-arrow'));
    const chip = element('span', 'J' + turn.id, 'turn-chip' + (turn === turns[turns.length - 1] && data.batch.active ? ' turn-current' : '')); chip.title = turn.chunks + ' chunk(s) · worker ' + turn.pid; $('history').append(chip);
  });
  renderComparisons(data.comparison);
}
function renderBatch(batch) {
  latestBatch = batch;
  $('batch-summary').textContent = batch.stagedCount + ' job' + (batch.stagedCount === 1 ? '' : 's') + ' staged';
  $('batch-help').textContent = batch.active ? 'Next batch waits until this one finishes.' : batch.stagedCount ? 'All staged jobs will enter the queue together.' : 'Add files before releasing a batch.';
  $('release-batch').disabled = releasing || batch.active || !batch.stagedCount;
  $('pace').disabled = releasing || batch.active;
  const turn = batch.currentTurn;
  $('active-turn').classList.toggle('is-active', !!turn);
  if (turn) {
    const range = (turn.startChunk + 1) + '–' + (turn.startChunk + turn.chunks);
    $('active-turn').textContent = 'Batch ' + batch.batchId + ' · J' + turn.id + ' · PID ' + turn.pid + ' · chunks ' + range + (turn.phase === 'reviewing' ? ' finished. Display hold before the next turn.' : ' processing…');
  } else $('active-turn').textContent = batch.active ? 'Batch ' + batch.batchId + ' queued. Waiting for a worker turn.' : batch.batchId ? 'Batch ' + batch.batchId + ' complete. Stage and release another batch.' : 'Stage a few jobs, then release your batch.';
}
$('release-batch').onclick = async () => {
  releasing = true; $('release-batch').disabled = true; $('pace').disabled = true;
  try {
    const response = await fetch('/api/batches/release', { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify({ paceMs: Number($('pace').value) }) });
    const data = await response.json(); if (!response.ok) throw new Error(data.error);
    $('batch-message').textContent = 'Batch ' + data.batchId + ': ' + data.ids.length + ' jobs released together.';
  } catch (error) { $('batch-message').textContent = error.message; }
  finally { releasing = false; previousState = ''; await refresh().catch(() => { if (latestBatch) renderBatch(latestBatch); }); }
};
async function demo(name, body = {}) {
  const response = await fetch('/api/demos/' + name, { method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body) });
  const data = await response.json(); if (!response.ok) throw new Error(data.error); return data;
}
for (const button of document.querySelectorAll('[data-demo]')) button.onclick = async () => {
  button.disabled = true; $('demo').textContent = 'Running ' + button.dataset.demo + ' demo…';
  try {
    let result;
    if (button.dataset.demo === 'deadlock') result = {
      circular: await demo('deadlock', { alloc: [[1,0],[0,1]], request: [[0,1],[1,0]], total: [1,1] }),
      clear: await demo('deadlock', { alloc: [[1,0],[0,1]], request: [[0,0],[1,0]], total: [1,1] }) };
    else result = await demo(button.dataset.demo);
    $('demo').textContent = JSON.stringify(result, null, 2);
  } catch (error) { $('demo').textContent = error.message; } finally { button.disabled = false; }
};
async function poll() {
  try { await refresh(); }
  catch (error) { $('workers').textContent = error.message; $('worker-summary').textContent = 'Connection interrupted'; previousState = ''; }
  setTimeout(poll, 250);
}
renderComparisons({});
poll();
