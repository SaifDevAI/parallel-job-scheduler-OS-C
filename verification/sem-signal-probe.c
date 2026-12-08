#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <stdatomic.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>
static int probe_wait(sem_t*);static int probe_post(sem_t*);static int probe_printf(const char*,...);
static pthread_t parent_thread,signaller;static atomic_int posted=0;static int early=0;
#define sem_wait probe_wait
#define sem_post probe_post
#define printf probe_printf
#include "../c-core/sem_demo.c"
#undef sem_wait
#undef sem_post
#undef printf
static void handler(int n){(void)n;}
static void *interrupt_wait(void *arg){(void)arg;usleep(30000);pthread_kill(parent_thread,SIGUSR1);return NULL;}
static int probe_wait(sem_t*s){if(s==&ready){parent_thread=pthread_self();pthread_create(&signaller,NULL,interrupt_wait,NULL);int rc=sem_wait(s),error=errno;printf("REAL sem_wait: rc=%d errno=%d (EINTR=%d)\n",rc,error,EINTR);return rc;}return sem_wait(s);}
static int probe_post(sem_t*s){if(s==&ready){usleep(150000);atomic_store(&posted,1);printf("READY POST now occurring\n");fflush(stdout);}return sem_post(s);}
static int probe_printf(const char*fmt,...){if(strstr(fmt,"parent thread received")){early=!atomic_load(&posted);printf("PARENT_READ_BEFORE_POST=%d\n",early);}va_list args;va_start(args,fmt);int rc=vprintf(fmt,args);va_end(args);fflush(stdout);return rc;}
int main(void){struct sigaction action={0};action.sa_handler=handler;sigemptyset(&action.sa_mask);sigaction(SIGUSR1,&action,NULL);int n=semaphore_demo();pthread_join(signaller,NULL);printf("original_demo_max=%d ordering_violation_observed=%d\n",n,early);return !early;}
