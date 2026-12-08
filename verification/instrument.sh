#!/bin/sh
set -eu
mkdir -p /evidence/probes
printf '\n$ gcc -pthread -Dpthread_create=tracked_create -Dpthread_join=tracked_join -c c-core/os_core.c -o /evidence/probes/pool.o\n'
gcc -pthread -Dpthread_create=tracked_create -Dpthread_join=tracked_join -c c-core/os_core.c -o /evidence/probes/pool.o
printf '\n$ gcc -pthread verification/pool-probe.c /evidence/probes/pool.o -o /evidence/probes/pool-probe\n'
gcc -pthread verification/pool-probe.c /evidence/probes/pool.o -o /evidence/probes/pool-probe
printf '\n$ /evidence/probes/pool-probe\n'
/evidence/probes/pool-probe
printf '\n$ gcc -pthread verification/sem-probe.c -o /evidence/probes/sem-probe\n'
gcc -pthread verification/sem-probe.c -o /evidence/probes/sem-probe
printf '\n$ /evidence/probes/sem-probe\n'
/evidence/probes/sem-probe
