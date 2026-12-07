#include "core.h"
#include <pthread.h>
#include <stdio.h>
/* Separate runs make the unsafe example a real, intentionally unprotected race. */
static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t demo_mutex = PTHREAD_MUTEX_INITIALIZER;
static volatile int counter;
static int use_lock;
static void *increment(void *arg) { int i; (void)arg; for(i=0;i<100;i++){if(use_lock)pthread_mutex_lock(&mutex);counter++;if(use_lock)pthread_mutex_unlock(&mutex);}return NULL; }
void mutex_demo(int *unsafe,int *safe) { pthread_t a,b; int mode; pthread_mutex_lock(&demo_mutex);for(mode=0;mode<2;mode++){counter=0;use_lock=mode;pthread_create(&a,NULL,increment,NULL);pthread_create(&b,NULL,increment,NULL);pthread_join(a,NULL);pthread_join(b,NULL);if(mode)*safe=counter;else *unsafe=counter;}printf("unsafe=%d safe=%d\n",*unsafe,*safe);pthread_mutex_unlock(&demo_mutex); }
#ifdef DEMO
int main(void){int u,s;mutex_demo(&u,&s);return s!=200;}
#endif
