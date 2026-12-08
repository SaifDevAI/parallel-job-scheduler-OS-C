#include <pthread.h>
#include <stdio.h>
#include "../c-core/core.h"
int created=0,joined=0;
int tracked_create(pthread_t *t,const pthread_attr_t *a,void *(*f)(void*),void *arg){int rc=pthread_create(t,a,f,arg);if(!rc)created++;return rc;}
int tracked_join(pthread_t t,void **r){int rc=pthread_join(t,r);if(!rc)joined++;return rc;}
int main(void){const unsigned char data[]="Hello world.";Counts out;int rc=analyze(data,sizeof data-1,&out);printf("ANALYZE RETURNED: rc=%d words=%ld created=%d joined=%d\n",rc,out.words,created,joined);pool_shutdown();printf("AFTER SHUTDOWN: created=%d joined=%d\n",created,joined);free_counts(&out);return rc;}
