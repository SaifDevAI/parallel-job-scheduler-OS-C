# Estimated burst extension verification

Date: 2026-12-08. This extension follows the earlier full OS audit; its original evidence remains unchanged.

Docker image os-lab-jobs:estimates was built using:

```sh
npm run test:c && npm run build && npm test && npm run test:estimates
```

All commands exited 0. New checks printed:

```text
PASS manual estimates 6/2/4/3: FCFS 6.50, SJF 4.00, RR 7.25; actual one-chunk dispatch unchanged
PASS defaults, invalid estimates, workload budget, non-preemptive images and async/sync parity
```

Browser validation used the unchanged sample.txt four times with manual estimates 6,2,4,3. Visible rows showed Est BT 6/2/4/3 and 1 chunk each. The live comparisons showed FCFS 6.50, SJF 4.00, RR 7.25. Model orders were J1→J2→J3→J4; J2→J4→J3→J1; and J1→J2→J3→J4→J1→J3→J4→J1. Browser console errors: [].

The native scheduler accepts optional nonPreemptive flags. For bursts [6,5,3], with only the middle image non-preemptive, RR quantum 2 yields order [0,1,2,0,2,0] and waits [8,2,9]. The image receives one complete estimated turn. Original callers without the flag retain their results.

No original test or expected number was changed. See test/estimated-burst.js for the added tests. Estimates affect simulations only; actual chunk processing and non-preemptive Sharp compression remain unchanged.
