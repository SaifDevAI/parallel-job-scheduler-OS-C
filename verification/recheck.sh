#!/bin/sh
# Run in an isolated project container with this source at /audit-src.
set -eu
cd /audit-src
mkdir -p /evidence
node verification/run.cjs
node -e "const fs = require('node:fs'); const steps = fs.readFileSync('/evidence/status.jsonl','utf8').trim().split('\n').map(JSON.parse); if (steps.length !== 12 || steps.some(s => s.code !== 0)) process.exit(1)"
npm run test:estimates
node verification/fixed-checks.cjs
node verification/signal-probes.cjs
node verification/scheduling-http.cjs
node verification/quantum.cjs
gcc -Wall -Wextra c-core/pipe_demo.c verification/pipe-wait.c -Wl,--wrap=waitpid -o /evidence/probes/pipe-wait
/evidence/probes/pipe-wait
status=0
PIPE_WAIT_ERROR=1 /evidence/probes/pipe-wait > /evidence/pipe-error.txt 2>&1 || status=$?
test "$status" -eq 1
grep -F 'waitpid: No child processes' /evidence/pipe-error.txt
echo 'PASS interrupted and failed pipe waits'
npm audit
npm audit --omit=dev
node verification/finalize.cjs
grep -x 'ZOMBIE_COUNT=0' /evidence/zombie-check.log
