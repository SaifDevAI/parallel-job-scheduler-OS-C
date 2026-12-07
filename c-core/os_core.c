#include "core.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <semaphore.h>
/* ASCII words, byte characters, sentence punctuation, blank-line paragraphs. */
typedef struct Task { const unsigned char *data; size_t len; Counts *out; sem_t done; struct Task *next; } Task;
static pthread_t threads[4];
static pthread_once_t once=PTHREAD_ONCE_INIT;
static pthread_mutex_t queue_lock=PTHREAD_MUTEX_INITIALIZER;
static sem_t available;
static Task *head=NULL,*tail=NULL;
static int stopping=0,started=0;
static void *pool_worker(void *arg);
static void start_pool(void){int i;sem_init(&available,0,0);for(i=0;i<4;i++){if(pthread_create(&threads[i],NULL,pool_worker,NULL))break;started++;}}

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
static void *pool_worker(void *arg){
    (void)arg;
    for(;;){
        sem_wait(&available);pthread_mutex_lock(&queue_lock);
        Task *task=head;
        if(task){head=task->next;if(!head)tail=NULL;}
        int stop=stopping;pthread_mutex_unlock(&queue_lock);
        if(task){count_chunk(task);sem_post(&task->done);}
        else if(stop)break;
    }
    return NULL;
}
int analyze(const unsigned char *data,size_t len,Counts *out){
    pthread_once(&once,start_pool);memset(out,0,sizeof(*out));if(!started)return -1;
    Task task={.data=data,.len=len,.out=out,.next=NULL};
    if(sem_init(&task.done,0,0))return -1;
    pthread_mutex_lock(&queue_lock);if(tail)tail->next=&task;else head=&task;tail=&task;pthread_mutex_unlock(&queue_lock);
    sem_post(&available);while(sem_wait(&task.done)!=0){}sem_destroy(&task.done);
    return out->error?-1:0;
}
void pool_shutdown(void){
    int i;if(!started)return;pthread_mutex_lock(&queue_lock);stopping=1;pthread_mutex_unlock(&queue_lock);
    for(i=0;i<started;i++)sem_post(&available);
    for(i=0;i<started;i++)pthread_join(threads[i],NULL);
    sem_destroy(&available);started=0;printf("C pool joined: all chunk work finished\n");
}
void free_counts(Counts *r) { int i; for(i=0;i<r->n;i++) free(r->top[i].word); free(r->top); }
#ifdef DEMO
int main(void) { const unsigned char s[]="Hello world.\n\nHello lab!\n"; Counts r; int rc=analyze(s,sizeof(s)-1,&r); pool_shutdown(); if(!rc) printf("words=%ld paragraphs=%ld\n",r.words,r.paragraphs); free_counts(&r); return rc != 0; }
#endif
