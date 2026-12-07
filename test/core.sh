#!/bin/sh
set -eu
cd "$(dirname "$0")/../c-core"
make all
for demo in os_core scheduler counter sem_demo deadlock pipe_demo shm_demo; do
  echo "Running $demo"
  "./$demo"
done
