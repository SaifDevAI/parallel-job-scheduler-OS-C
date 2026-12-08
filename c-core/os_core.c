#include "core.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <semaphore.h>
#include <errno.h>

#define POOL_SIZE 2
typedef struct { const unsigned char *data; size_t len; Counts *out; } Task;
typedef struct {
    Task tasks[POOL_SIZE];
    int n, next, error;
    pthread_mutex_t mutex;
    sem_t available;
} Pool;

/* ASCII words, bytes, punctuation sentences, blank-line paragraphs. */
static void *count_chunk(void *arg) {
    Task *t = arg; Counts *r = t->out; size_t i = 0; int in_para = 0, line_text = 0;
    r->chars = (long)t->len;
    r->top = calloc(MAX_WORDS, sizeof(Word));
    if (!r->top) { r->error = 1; return NULL; }
    while (i < t->len) {
        unsigned char c = t->data[i];
        if (c == '.' || c == '!' || c == '?') r->sentences++;
        if (c == '\n') { if (!line_text) in_para = 0; line_text = 0; }
        else if (!isspace(c)) { if (!in_para) { r->paragraphs++; in_para = 1; } line_text = 1; }
        if (isalnum(c) && c < 128) {
            size_t start = i, j; int k;
            while (i < t->len && t->data[i] < 128 && isalnum(t->data[i])) i++;
            size_t len = i - start;
            char *s = malloc(len + 1);
            if (!s) { r->error = 1; break; }
            for (j = 0; j < len; j++) s[j] = (char)tolower(t->data[start+j]);
            s[len] = 0; r->words++;
            for (k = 0; k < r->n; k++) if (!strcmp(r->top[k].word, s)) break;
            if (k < r->n) { r->top[k].count++; free(s); }
            else if (r->n < MAX_WORDS) { r->top[r->n].word = s; r->top[r->n++].count = 1; }
            else { free(s); r->error = 1; break; }
        } else i++;
    }
    return NULL;
}

static int wait_ready(sem_t *s) {
    int rc;
    do { rc = sem_wait(s); } while (rc == -1 && errno == EINTR);
    return rc;
}

static void *pool_worker(void *arg) {
    Pool *pool = arg;
    for (;;) {
        if (wait_ready(&pool->available) == -1) {
            pthread_mutex_lock(&pool->mutex);
            pool->error = 1;
            pthread_mutex_unlock(&pool->mutex);
            return NULL;
        }
        pthread_mutex_lock(&pool->mutex);
        int i = pool->next++;
        pthread_mutex_unlock(&pool->mutex);
        if (i >= pool->n) return NULL;
        count_chunk(&pool->tasks[i]);
    }
}

/* A native piece also ends at a blank line, preserving paragraphs. */
static size_t piece_end(const unsigned char *data, size_t len, size_t from) {
    size_t i, j;
    for (i = from; i < len; i++) if (data[i] == '\n') {
        j = i + 1;
        while (j < len && (data[j] == ' ' || data[j] == '\t' || data[j] == '\r')) j++;
        if (j < len && data[j] == '\n') return j + 1;
    }
    return len;
}

static int merge_counts(Counts *out, Counts *part) {
    int i, j;
    out->words += part->words; out->chars += part->chars;
    out->sentences += part->sentences; out->paragraphs += part->paragraphs;
    for (i = 0; i < part->n; i++) {
        for (j = 0; j < out->n; j++)
            if (!strcmp(out->top[j].word, part->top[i].word)) break;
        if (j < out->n) out->top[j].count += part->top[i].count;
        else {
            if (out->n == MAX_WORDS) return -1;
            out->top[out->n++] = part->top[i];
            part->top[i].word = NULL; /* transfer ownership */
        }
    }
    return 0;
}

int analyze(const unsigned char *data, size_t len, Counts *out) {
    Pool pool = {0};
    Counts parts[POOL_SIZE] = {{0}};
    pthread_t threads[POOL_SIZE];
    size_t start = 0, end;
    int i, created = 0, initialized = 0, rc = -1;
    memset(out, 0, sizeof(*out));
    if (pthread_mutex_init(&pool.mutex, NULL)) return -1;
    do {
        end = pool.n == 0 ? piece_end(data, len, len / 2) : len;
        pool.tasks[pool.n] = (Task){start ? data + start : data, end - start, &parts[pool.n]};
        pool.n++; start = end;
    } while (start < len && pool.n < POOL_SIZE);
    /* All tasks and stop tokens exist before the workers start. */
    if (sem_init(&pool.available, 0, pool.n * 2)) goto cleanup;
    initialized = 1;
    for (i = 0; i < pool.n; i++) {
        if (pthread_create(&threads[created], NULL, pool_worker, &pool)) break;
        created++;
    }
    if (!created) goto cleanup;
    for (i = 0; i < created; i++) pthread_join(threads[i], NULL);
    /* Every native worker is joined before publishing or freeing its data. */
    if (pool.error) goto cleanup;
    out->top = calloc(MAX_WORDS, sizeof(Word));
    if (!out->top) goto cleanup;
    for (i = 0; i < pool.n; i++)
        if (parts[i].error || merge_counts(out, &parts[i])) goto cleanup;
    rc = 0;
    printf("C chunk pool joined: threads=%d words=%ld chars=%ld\n", created, out->words, out->chars);
cleanup:
    for (i = 0; i < pool.n; i++) free_counts(&parts[i]);
    if (initialized) sem_destroy(&pool.available);
    pthread_mutex_destroy(&pool.mutex);
    return rc;
}

void pool_shutdown(void) {
    /* Compatibility hook: each pool has already joined inside analyze(). */
}

void free_counts(Counts *r) {
    int i;
    for (i = 0; i < r->n; i++) free(r->top[i].word);
    free(r->top);
}
#ifdef DEMO
int main(void) {
    const unsigned char data[] = "Hello world.\n\nHello lab!\n";
    Counts r;
    int rc = analyze(data, sizeof(data) - 1, &r);
    if (!rc) printf("words=%ld paragraphs=%ld\n", r.words, r.paragraphs);
    free_counts(&r);
    return rc != 0;
}
#endif
