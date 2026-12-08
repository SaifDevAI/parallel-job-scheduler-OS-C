# Parallel Job Processing & Scheduling System

**An Operating Systems lab project built with C, Node.js, and a live web dashboard.** Stage text and image jobs, release a batch together, and follow real Round Robin dispatch across worker processes. Compare the same workload using FCFS, SJF, and RR.

The web interface handles uploads and results. The C core handles text counting, pthreads, scheduling calculations, synchronization, and deadlock detection. A small N-API bridge connects them.

[Quick start](#quick-start) · [Using the dashboard](#using-the-dashboard) · [Scheduling explained](#scheduling-explained) · [Code examples](#code-examples) · [Tests](#tests) · [Project structure](#project-structure)

## Features

- **Batch release:** uploaded jobs stay staged until you click **Release batch**. Every job in that batch receives the same release timestamp.
- **Text analysis:** word and character counts, sentences, paragraphs, top words, and a case-insensitive keyword search.
- **Image compression:** JPG/PNG processing with Sharp, configurable quality, size comparison, and a downloadable result.
- **Real Round Robin dispatch:** text jobs receive up to two chunks per turn; unfinished jobs return to the queue. Images run non-preemptively.
- **Worker processes:** Node Cluster starts one worker per CPU core and replaces a worker if it exits.
- **C thread pool:** each chunk uses a scoped pthread pool with a mutex-protected task queue and checked semaphore waits; all workers join before its result is returned.
- **OS experiments:** mutex counter, binary/counting/signalling semaphores, deadlock detection, pipes, and System V shared memory.
- **Live dashboard:** worker PIDs, job states, chunk progress, dispatch history, and FCFS/SJF/RR tables. Plain HTML, CSS, and JavaScript.

## Quick start

### Option A: Docker

Install Docker with Linux containers enabled, then:

```bash
git clone https://github.com/SaifDevAI/parallel-job-scheduler-OS-C.git
cd parallel-job-scheduler-OS-C
docker build -t os-lab-jobs .
docker run --rm --name os-scheduler -p 127.0.0.1:3000:3000 os-lab-jobs
```

Open **http://localhost:3000**. The image builds the C demos and native addon and runs the acceptance tests during the build. Stop the app with **Ctrl+C** in the terminal, or `docker stop os-scheduler` from another terminal.

### Option B: Linux / Linux VM / WSL

Prerequisites: **Node.js 18.17+**, npm, GCC, G++, Make, and Python 3. The tested Docker environment uses Node.js 20 on Debian Linux.

```bash
sudo apt-get update
sudo apt-get install -y build-essential python3

git clone https://github.com/SaifDevAI/parallel-job-scheduler-OS-C.git
cd parallel-job-scheduler-OS-C
npm install
npm run test:c
npm run build
npm test
npm start
```

Open **http://localhost:3000** inside the VM. Native Windows cannot run the POSIX C demos directly; use Docker or Linux.

To access a VM server from the host machine, start it with `HOST=0.0.0.0 npm start`, configure your VM networking, and visit `http://<vm-ip>:3000`. The default server address is loopback; use a trusted local network for this lab app.

## Using the dashboard

1. Select **Text analysis** or **Image compression**.
2. Choose a file. Text jobs accept `.txt`; image jobs accept `.jpg`, `.jpeg`, or `.png`. The upload limit is **16 MiB**.
3. Optionally enter one ASCII keyword, or select image quality from **1–100**.
4. Click **Add to staged jobs**. Repeat to build a batch.
5. Choose **Instant**, **1 second**, or **2 seconds** presentation pacing and click **Release batch**.
6. Watch the selected worker, chunk progress, dispatch order, and results. Download compressed images from their job rows.

Job lifecycle:

```text
staged → queued → running → done
                    ↓
                 queued    (text job has more chunks)
```

Pacing holds a completed turn on screen before the next turn begins. It does **not** make C or Sharp pretend to be computing during the hold. New uploads stay staged for the next batch, and a second batch cannot be released while the current one is active.

## Scheduling explained

The dashboard compares a **logical scheduling model**, not measured CPU milliseconds:

| Term | Meaning in this project |
|---|---|
| Arrival time (AT) | 0 for every job in the released batch |
| Burst time (BT) | Number of text chunks; one image is one non-preemptive unit |
| Completion time (CT) | Logical time when the simulated job finishes |
| Turnaround time (TAT) | CT − AT |
| Waiting time (WT) | TAT − BT |
| RR quantum | 2 chunk units |

**FCFS** follows release order. **SJF** selects the shortest available job; equal bursts retain FCFS order. **RR** executes up to two chunk units, then requeues unfinished jobs.

### Try a workload with visible differences

Stage these files **in this order**, then release them **as one batch**:

1. [6-chunks.txt](test/scheduling/6-chunks.txt)
2. [2-chunks.txt](test/scheduling/2-chunks.txt)
3. [4-chunks.txt](test/scheduling/4-chunks.txt)
4. [3-chunks.txt](test/scheduling/3-chunks.txt)

With all arrivals at 0, expected average waiting times are:

| Algorithm | Average WT |
|---|---:|
| FCFS | **6.50** |
| SJF | **4.00** |
| RR, quantum 2 | **7.25** |

SJF runs the 2-, 3-, 4-, then 6-unit jobs. RR repeatedly rotates unfinished jobs. The tables show per-job waiting/turnaround and each algorithm’s dispatch sequence.

**Why might the results match?** If every job has burst 1, all finish within RR’s quantum. SJF breaks the ties in release order, so all three schedules match. Also, equal *average* waiting times can occur even when individual waiting times differ.

Presentation delays are excluded from these calculations. The real worker processes can execute a turn’s text chunks in parallel, so logical chunk times are not a wall-clock performance benchmark. Image size or compression duration does not change its one-unit lab model.

## Architecture

```mermaid
flowchart LR
    UI[One-page dashboard] --> API[Express primary process]
    API --> Stage[Staged uploads]
    Stage -->|Release batch| Queue[Central ready queue]
    Queue --> RR[RR dispatcher]
    RR --> Workers[Cluster worker processes]
    Workers -->|Text Buffers| Addon[N-API AsyncWorker]
    Addon --> Pool[C pthread pool]
    Workers -->|Images| Sharp[Sharp compression]
    Pool --> Results[Partial results]
    Sharp --> Results
    Results --> API
    API --> UI
```

There is **one active scheduling turn** globally, making RR order easy to observe. Within a text turn, up to two chunks execute in parallel. Workers are selected across turns; the app does not run every queued job simultaneously.

The server uses `core.schedule.async()` and `core.detectDeadlock.async()` for scheduling and resource detection. Their C algorithms execute in `Napi::AsyncWorker`; comparisons are cached per released batch. The synchronous `schedule()` / `detectDeadlock()` helpers retain their existing lab/test contracts and block their caller, so application code should use the asynchronous variants.

The addon is `build/Release/os_core.node`. C reads each chunk’s Buffer pointer with `napi_get_buffer_info`; no JSON/string conversion is used at that boundary. Cluster IPC still transports buffers between separate processes, so “zero-copy” describes the **worker-to-addon boundary**, not the entire upload pipeline.

`c-core/bridge.cc` is the small C++ adapter required by `node-addon-api`’s `Napi::AsyncWorker`. The OS algorithms and text processing remain in plain C.

## Code examples

### Analyze a chunk through the addon

Build first, then run this from the repository root:

```javascript
const core = require('./build/Release/os_core.node');

async function main() {
  const result = await core.analyzeChunk(Buffer.from('Hello world.'));
  console.log(result.words);      // 2
  console.log(result.chars);      // 12
  console.log(result.sentences);  // 1
}
main().catch(console.error);
```

One asynchronous call is made per chunk. The wrapper retains the Buffer until the C work completes:

```cpp
void *ptr;
size_t len;
napi_get_buffer_info(env, b, &ptr, &len);
work->data = static_cast<unsigned char*>(ptr);
work->len = len;
work->Queue();
```

See [bridge.cc](c-core/bridge.cc) for argument checks and Buffer lifetime handling.

### Compare schedules directly

```javascript
const core = require('./build/Release/os_core.node');
const jobs = [6, 2, 4, 3].map(burst => ({ arrival: 0, burst }));

for (const algorithm of ['FCFS', 'SJF', 'RR']) {
  const result = core.schedule(jobs, algorithm, 2);
  console.log(algorithm, result.averageWT);
}
// FCFS 6.5
// SJF 4
// RR 7.25
```

### Asynchronous server calls

```javascript
const core = require('./build/Release/os_core.node');
const jobs = [6, 2, 4, 3].map(burst => ({ burst }));

async function compare() {
  const table = await core.schedule.async(jobs, 'RR', 2);
  console.log(table.averageWT); // 7.25
}
compare().catch(console.error);
```

The numerical results are identical to the synchronous lab helper. The dashboard API, dispatcher, and comparisons use the asynchronous path. See [VERIFICATION_REPORT.md](VERIFICATION_REPORT.md) for before/after evidence.

### Detect a circular wait

```javascript
const core = require('./build/Release/os_core.node');
const result = core.detectDeadlock(
  [[1, 0], [0, 1]],  // allocation
  [[0, 1], [1, 0]],  // outstanding requests
  [1, 1]             // total resources
);
console.log(result.message);     // Deadlock detected
console.log(result.deadlocked);  // [0, 1]
```

The C implementation marks processes with no allocation, repeatedly releases allocations of satisfiable processes, and reports any processes left unmarked. See [deadlock.c](c-core/deadlock.c).

## HTTP API

| Method | Endpoint | Purpose |
|---|---|---|
| GET | `/api/jobs` | Jobs, workers, batch state, history, and comparison tables |
| POST | `/api/jobs` | Stage a multipart upload: `file`, `type`, optional `keyword` / `quality` |
| POST | `/api/batches/release` | Release staged jobs; `paceMs` accepts 0, 1000, or 2000 |
| GET | `/api/jobs/:id/download` | Download a completed compressed image |
| POST | `/api/demos/mutex` | Unsafe/safe counter results |
| POST | `/api/demos/semaphore` | Maximum observed concurrent printers |
| POST | `/api/demos/deadlock` | Allocation/request/total resource detection |
| POST | `/api/demos/schedule` | Scheduling table for supplied jobs and algorithm |

Stage and release a text job from a Linux terminal:

```bash
curl -F 'file=@test/sample.txt' -F 'type=text' -F 'keyword=hello' \
  http://localhost:3000/api/jobs

curl -H 'Content-Type: application/json' -d '{"paceMs":1000}' \
  http://localhost:3000/api/batches/release

curl http://localhost:3000/api/jobs
```

## Tests

```bash
npm run test:c   # Compile and execute all seven standalone C demos
npm run build    # Build the N-API addon with node-gyp
npm test         # Run native and HTTP acceptance tests
```

The acceptance suite starts its own server on port **3107** and stops it afterwards. It verifies:

- The known sample: **5 words, 28 character bytes, 2 sentences, 2 paragraphs**.
- A safe mutex counter of **200**, and no more than **3** concurrent printers.
- FCFS/SJF/RR calculations, equal-burst behavior, and fixture chunk counts.
- Circular-wait and non-deadlocked resource examples.
- Staging without execution, shared release timestamps, visible pacing, and next-batch isolation.
- Real mixed-job RR dispatch, distinct worker PIDs, worker replacement, and image size/download behavior.

The Docker build runs these checks too. Do not run acceptance tests against an app’s production process; use their separate test server/environment.

## Project structure

```text
.
├── client/                  # Single-page dashboard: HTML, CSS, JavaScript
├── server/
│   ├── index.js             # HTTP API, uploads, Cluster lifecycle
│   ├── queue.js             # Job records and central ready queue
│   ├── scheduler.js         # Batch release, RR turns, comparisons, pacing
│   └── jobs.js              # Chunk preparation, aggregation, Sharp
├── c-core/
│   ├── os_core.c            # Text analysis and scoped, joined pthread pools
│   ├── bridge.cc            # Thin N-API AsyncWorker adapter
│   ├── scheduler.c          # FCFS, SJF, RR, waiting/turnaround calculations
│   ├── counter.c            # Mutex race-condition demonstration
│   ├── sem_demo.c           # Binary, counting, and signalling semaphores
│   ├── deadlock.c           # Resource-matrix detection algorithm
│   ├── pipe_demo.c          # fork, PID tracing, pipes, waitpid
│   ├── shm_demo.c           # System V shared memory and process signalling
│   ├── core.h               # Shared C declarations
│   └── Makefile             # Standalone demo builds
├── test/
│   ├── sample.txt           # Hand-counted text fixture
│   ├── scheduling/          # 6/2/4/3-chunk teaching examples
│   ├── core.sh              # Standalone C checks
│   └── test.js              # Acceptance tests
├── binding.gyp              # Native addon build definition
├── Dockerfile               # Linux build, tests, and app runtime
├── DESIGN.md                # Dashboard design notes
└── package.json
```

## Text rules and practical limits

Words are ASCII alphanumeric sequences; matching ignores case. Characters are **bytes**, so a multibyte Unicode character can contribute more than one. Each `.`, `!`, or `?` counts as a sentence boundary; blank lines separate paragraphs.

Text is split near **32 KiB**, only after blank lines, preserving whole words and paragraphs. A large paragraph remains whole. The final top-ten word list is combined from C-produced chunk frequencies.

This is a local teaching app: no accounts, database, or persisted queue. Restarting clears job records; uploaded files remain on disk. Sessions are bounded to 256 jobs, 1,000 chunks per job, and 90,000 total logical burst units. A chunk supports up to 65,536 distinct words. PNG/JPEG compression is content-dependent and is not guaranteed to make every possible image smaller.

The current dependency set retains Node 18 compatibility and has known npm audit advisories, including Sharp. Use trusted lab files locally; review dependency updates before exposing an instance publicly. Patched Sharp versions require a newer Node baseline. No license has been selected for this repository.

## Troubleshooting

| Problem | Check |
|---|---|
| `os_core.node` missing | Run `npm run build` on Linux before starting or testing. |
| node-gyp cannot find a compiler/Python | Install `build-essential` and `python3`; allow Node header downloads. |
| Port 3000 is occupied | Stop the other instance, use `PORT=3001 npm start`, or map Docker port `3001:3000`. |
| Staged jobs do not run | Click **Release batch** after uploading all desired files. |
| Scheduling tables match | Check burst sizes; one-chunk jobs often yield identical schedules. |
| Text file stays in one chunk | Large unbroken paragraphs are intentionally kept whole. |
| Host browser cannot reach the VM | Use the VM’s IP, check its network mode, and bind `HOST=0.0.0.0` on a trusted network. |
