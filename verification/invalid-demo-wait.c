#define _DEFAULT_SOURCE
#include <errno.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
static atomic_int calls;
static int invalid_wait(sem_t*s){(void)s;atomic_fetch_add(&calls,1);errno=EINVAL;return -1;}
#define sem_wait invalid_wait
#include "../c-core/sem_demo.c"
#undef sem_wait
int main(void){int rc=semaphore_demo();printf("INVALID DEMO WAIT: rc=%d calls=%d\n",rc,atomic_load(&calls));return rc!=-1||atomic_load(&calls)!=8;}
