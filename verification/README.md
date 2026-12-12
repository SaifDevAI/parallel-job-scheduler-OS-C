# Reproducing the OS verification

Original tests in test/ and expected values are unchanged. Evidence before fixes is in evidence/; the fresh post-fix run is in fixed-evidence/. See ../VERIFICATION_REPORT.md for the conclusions.

For the current dependency set, build the project image using the Docker quick start. Then run the full recheck in a separate container. The audit starts its own servers and uses the Node headers in the image. It needs network access for npm advisory checks.

```sh
docker run --rm --init -e npm_package_config_node_gyp_nodedir=/usr/local os-lab-jobs sh -ec 'mkdir /audit-src && cp -a /app/. /audit-src/ && cd /audit-src && sh verification/recheck.sh'
```

The commands below reproduce the earlier OS audit from a Linux container with this source at /audit-src, an empty writable /evidence, and GCC/G++/Make/Python:

```sh
cd /audit-src
node verification/run.cjs
node verification/fixed-checks.cjs
node verification/signal-probes.cjs
node verification/scheduling-http.cjs
node verification/finalize.cjs
```

run.cjs installs/builds fresh, starts its own server on internal port 3000 and records the unchanged acceptance suite, C demos, thirteen additional checks, instrumentation and source/hash evidence. fixed-checks.cjs adds six positive regressions, including a second server on internal port 3201 whose synchronous scheduling/deadlock methods throw if called. Stop the isolated container afterwards to stop both background services. Do not run this against the user's live uploads/session.

The original sem-signal fault detector exits 1 when the old bug no longer occurs. That historical negative control is retained unchanged; fixed-sem-signal.c adds the positive corrected-behavior check. The two test/ protected hashes are in protected-hashes.json. Probe executables are intentionally not committed.
