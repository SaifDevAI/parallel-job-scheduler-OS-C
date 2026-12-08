#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <pthread.h>
#include <semaphore.h>
#include <string.h>
#include <assert.h>
#include <unistd.h>
static pthread_mutex_t trace_lock=PTHREAD_MUTEX_INITIALIZER;
static int created,joined,writers,max_writers,posted,consumed;
static int trace_init(sem_t*,int,unsigned int);
static int trace_wait(sem_t*);
static int trace_post(sem_t*);
static int trace_destroy(sem_t*);
static int trace_create(pthread_t*,const pthread_attr_t*,void *(*)(void*),void*);
static int trace_join(pthread_t,void**);
static FILE *trace_tmpfile(void);
static int trace_fprintf(FILE*,const char*,...);
static int trace_printf(const char*,...);
static int trace_fclose(FILE*);
#define sem_init trace_init
#define sem_wait trace_wait
#define sem_post trace_post
#define sem_destroy trace_destroy
#define pthread_create trace_create
#define pthread_join trace_join
#define tmpfile trace_tmpfile
#define fprintf trace_fprintf
#define printf trace_printf
#define fclose trace_fclose
#include "../c-core/sem_demo.c"
#undef sem_init
#undef sem_wait
#undef sem_post
#undef sem_destroy
#undef pthread_create
#undef pthread_join
#undef tmpfile
#undef fprintf
#undef printf
#undef fclose
static int trace_init(sem_t *s,int shared,unsigned int value){printf("SEM INIT count=%u pshared=%d\n",value,shared);if(value==0){posted=0;consumed=0;}return sem_init(s,shared,value);}
static int trace_wait(sem_t *s){int rc=sem_wait(s);if(s==&ready&&!rc){pthread_mutex_lock(&trace_lock);assert(posted);consumed=1;pthread_mutex_unlock(&trace_lock);printf("READY WAIT returned only after post\n");}return rc;}
static int trace_post(sem_t *s){if(s==&ready){pthread_mutex_lock(&trace_lock);assert(result==42);posted=1;pthread_mutex_unlock(&trace_lock);printf("READY POST producer result=%d\n",result);}return sem_post(s);}
static int trace_destroy(sem_t *s){assert(joined==created);printf("DESTROY after joins: %d/%d\n",joined,created);return sem_destroy(s);}
static int trace_create(pthread_t*t,const pthread_attr_t*a,void*(*f)(void*),void*arg){int rc=pthread_create(t,a,f,arg);if(!rc)created++;return rc;}
static int trace_join(pthread_t t,void**r){int rc=pthread_join(t,r);if(!rc)joined++;return rc;}
static FILE *trace_tmpfile(void){return fopen("/evidence/binary-output.txt","w+");}
static int trace_fprintf(FILE *stream,const char *fmt,...){pthread_mutex_lock(&trace_lock);writers++;if(writers>max_writers)max_writers=writers;pthread_mutex_unlock(&trace_lock);usleep(1000);va_list args;va_start(args,fmt);int rc=vfprintf(stream,fmt,args);va_end(args);pthread_mutex_lock(&trace_lock);writers--;pthread_mutex_unlock(&trace_lock);return rc;}
static int trace_printf(const char *fmt,...){if(strstr(fmt,"parent thread received"))assert(consumed);va_list args;va_start(args,fmt);int rc=vprintf(fmt,args);va_end(args);return rc;}
static int trace_fclose(FILE *stream){char data[128]={0};fflush(stream);rewind(stream);size_t n=fread(data,1,sizeof data-1,stream);assert(n==22);assert(!strcmp(data,"one writer\none writer\n"));printf("BINARY FILE exact bytes=%zu content=%s",n,data);return fclose(stream);}
int main(void){for(int i=0;i<3;i++){max_writers=0;int max=semaphore_demo();printf("PROBE RUN %d: max_writers=%d max_printers=%d signal_consumed=%d\n",i+1,max_writers,max,consumed);assert(max_writers==1);assert(max<=3);assert(consumed);}return 0;}
