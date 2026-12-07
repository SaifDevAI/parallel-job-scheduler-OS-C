# See the scheduling differences
Stage 6-chunks.txt, 2-chunks.txt, 4-chunks.txt, then 3-chunks.txt, in that order.
Release them as one batch. Text is paragraph-aligned to produce the named chunk counts.
Expected average waiting: FCFS 6.50; SJF 4.00; RR (quantum 2) 7.25.
These are logical chunk units. Image jobs always use one unit and run non-preemptively.
