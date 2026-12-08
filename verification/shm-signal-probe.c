#define _DEFAULT_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <semaphore.h>
#include <signal.h>
#include <errno.h>
#include <unistd.h>
static int probe_wait(sem_t*);static int probe_post(sem_t*);static int probe_printf(const char*,...);
#define sem_wait probe_wait
#define sem_post probe_post
#define printf probe_printf
#define main lab_main
#include "../c-core/shm_demo.c"
#undef sem_wait
#undef sem_post
#undef printf
#undef main
static void handler(int n){(void)n;}
static int probe_wait(sem_t*s){ualarm(30000,0);int rc=sem_wait(s),error=errno,value=-1;sem_getvalue(s,&value);printf("SHM REAL sem_wait: rc=%d errno=%d (EINTR=%d) semaphoreValue=%d\n",rc,error,EINTR,value);fflush(stdout);return rc;}
static int probe_post(sem_t*s){usleep(150000);printf("SHM CHILD POST now occurring\n");fflush(stdout);return sem_post(s);}
static int probe_printf(const char*fmt,...){va_list args;va_start(args,fmt);int rc=vprintf(fmt,args);va_end(args);fflush(stdout);return rc;}
int main(void){struct sigaction action={0};action.sa_handler=handler;sigemptyset(&action.sa_mask);sigaction(SIGALRM,&action,NULL);return lab_main();}
