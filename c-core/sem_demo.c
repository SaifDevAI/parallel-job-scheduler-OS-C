#define _DEFAULT_SOURCE
#include "core.h"
#include <pthread.h>
#include <semaphore.h>
#include <stdio.h>
#include <unistd.h>
static sem_t writer,printers,ready;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER, demo_lock=PTHREAD_MUTEX_INITIALIZER;
static int active,maximum,result;
static FILE *output;
static void *print_job(void *arg){(void)arg;sem_wait(&printers);pthread_mutex_lock(&lock);active++;if(active>maximum)maximum=active;pthread_mutex_unlock(&lock);usleep(10000);pthread_mutex_lock(&lock);active--;pthread_mutex_unlock(&lock);sem_post(&printers);return NULL;}
static void *write_job(void *arg){(void)arg;sem_wait(&writer);fprintf(output,"one writer\n");sem_post(&writer);return NULL;}
static void *prepare(void *arg){(void)arg;result=42;sem_post(&ready);return NULL;}
int semaphore_demo(void){pthread_t t[5],a,b,child;int i;pthread_mutex_lock(&demo_lock);active=maximum=0;output=tmpfile();if(!output){pthread_mutex_unlock(&demo_lock);return -1;}sem_init(&writer,0,1);sem_init(&printers,0,3);sem_init(&ready,0,0);pthread_create(&a,NULL,write_job,NULL);pthread_create(&b,NULL,write_job,NULL);for(i=0;i<5;i++)pthread_create(&t[i],NULL,print_job,NULL);pthread_create(&child,NULL,prepare,NULL);sem_wait(&ready);printf("parent thread received child thread result=%d\n",result);pthread_join(child,NULL);pthread_join(a,NULL);pthread_join(b,NULL);for(i=0;i<5;i++)pthread_join(t[i],NULL);fclose(output);sem_destroy(&writer);sem_destroy(&printers);sem_destroy(&ready);i=maximum;pthread_mutex_unlock(&demo_lock);return i;}
#ifdef DEMO
int main(void){int n=semaphore_demo();printf("max printers=%d\n",n);return n<1||n>3;}
#endif
