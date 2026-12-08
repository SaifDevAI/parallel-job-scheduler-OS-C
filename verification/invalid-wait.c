#include <errno.h>
#include <semaphore.h>
#include <stdatomic.h>
#include <stdio.h>
#include "../c-core/core.h"
static atomic_int calls;
int invalid_wait(sem_t*s){(void)s;atomic_fetch_add(&calls,1);errno=EINVAL;return -1;}
int main(void){Counts out;const unsigned char data[]="one two";int rc=analyze(data,sizeof(data)-1,&out);printf("INVALID WAIT: rc=%d calls=%d\n",rc,atomic_load(&calls));free_counts(&out);return rc!=-1||atomic_load(&calls)<1||atomic_load(&calls)>2;}
