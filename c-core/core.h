#ifndef CORE_H
#define CORE_H
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
#define MAX_WORDS 65536
#define MAX_JOBS 256
#define MAX_RES 32
typedef struct { char *word; long count; } Word;
typedef struct { long words, chars, sentences, paragraphs; int n, error; Word *top; } Counts;
int analyze(const unsigned char *data, size_t len, Counts *out);
void pool_shutdown(void);
void free_counts(Counts *out);
void mutex_demo(int *unsafe, int *safe);
int semaphore_demo(void);
int detect(int n, int m, int a[MAX_JOBS][MAX_RES], int q[MAX_JOBS][MAX_RES], int *total, int *dead);
int turn_size(int remaining, int quantum);
int schedule_jobs(int n, const int *at, const int *bt, const int *non_preemptive, int algorithm, int quantum, int *order, int *wt, int *tat);
int schedule_core(int n, const int *at, const int *bt, int algorithm, int quantum, int *order, int *wt, int *tat);
#ifdef __cplusplus
}
#endif
#endif
