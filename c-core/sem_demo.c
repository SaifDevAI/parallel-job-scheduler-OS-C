#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include "core.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>
#include <errno.h>

static sem_t writer, printers, ready;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t demo_lock = PTHREAD_MUTEX_INITIALIZER;
static int active, maximum, result, failed;
static FILE *output;

static int wait_ready(sem_t *s) {
    int rc;
    do { rc = sem_wait(s); } while (rc == -1 && errno == EINTR);
    return rc;
}
static void record_error(void) {
    pthread_mutex_lock(&lock);
    failed = 1;
    pthread_mutex_unlock(&lock);
}
static void *print_job(void *arg) {
    (void)arg;
    if (wait_ready(&printers)) { record_error(); return NULL; }
    pthread_mutex_lock(&lock);
    active++;
    if (active > maximum) maximum = active;
    pthread_mutex_unlock(&lock);
    usleep(10000);
    pthread_mutex_lock(&lock);
    active--;
    pthread_mutex_unlock(&lock);
    if (sem_post(&printers)) record_error();
    return NULL;
}
static void *write_job(void *arg) {
    (void)arg;
    if (wait_ready(&writer)) { record_error(); return NULL; }
    if (fprintf(output, "one writer\n") < 0) record_error();
    if (sem_post(&writer)) record_error();
    return NULL;
}
static void *prepare(void *arg) {
    (void)arg;
    result = 42; /* declared signalling payload */
    if (sem_post(&ready)) record_error();
    return NULL;
}
int semaphore_demo(void) {
    pthread_t threads[8];
    int i, created = 0, rc = -1;
    pthread_mutex_lock(&demo_lock);
    active = maximum = failed = 0;
    output = tmpfile();
    if (!output) goto unlock;
    if (sem_init(&writer, 0, 1)) goto close_file;
    if (sem_init(&printers, 0, 3)) goto destroy_writer;
    if (sem_init(&ready, 0, 0)) goto destroy_printers;
    for (i = 0; i < 8; i++) {
        void *(*function)(void *) = i < 2 ? write_job : i < 7 ? print_job : prepare;
        if (pthread_create(&threads[created], NULL, function, NULL)) {
            record_error();
            break;
        }
        created++;
    }
    if (created == 8) {
        if (wait_ready(&ready)) record_error();
        else printf("parent thread received child thread result=%d\n", result);
    }
    for (i = 0; i < created; i++) pthread_join(threads[i], NULL);
    if (!failed && created == 8) rc = maximum;
    sem_destroy(&ready);
destroy_printers:
    sem_destroy(&printers);
destroy_writer:
    sem_destroy(&writer);
close_file:
    fclose(output);
unlock:
    pthread_mutex_unlock(&demo_lock);
    return rc;
}
#ifdef DEMO
int main(void) {
    int n = semaphore_demo();
    printf("max printers=%d\n", n);
    return n < 1 || n > 3;
}
#endif
