#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <semaphore.h>
#include <fcntl.h>
struct Shared { sem_t ready; int words; };
int main(void){char path[]="/tmp/os-shm-XXXXXX";int fd=mkstemp(path),status;if(fd<0)return 1;close(fd);key_t key=ftok(path,65);if(key==(key_t)-1){unlink(path);return 1;}int id=shmget(key,sizeof(struct Shared),0600|IPC_CREAT|IPC_EXCL);if(id<0){unlink(path);return 1;}struct Shared *p=shmat(id,NULL,0);if(p==(void*)-1){shmctl(id,IPC_RMID,NULL);unlink(path);return 1;}if(sem_init(&p->ready,1,0)){shmdt(p);shmctl(id,IPC_RMID,NULL);unlink(path);return 1;}pid_t pid=fork();if(pid==0){p->words=4;sem_post(&p->ready);shmdt(p);_exit(0);}if(pid<0){sem_destroy(&p->ready);shmdt(p);shmctl(id,IPC_RMID,NULL);unlink(path);return 1;}int reader=shmget(key,sizeof(struct Shared),0600);if(reader!=id)return 1;sem_wait(&p->ready);printf("shared result words=%d parent=%d child=%d\n",p->words,getpid(),pid);waitpid(pid,&status,0);int ok=p->words==4&&WIFEXITED(status)&&WEXITSTATUS(status)==0;sem_destroy(&p->ready);shmdt(p);shmctl(id,IPC_RMID,NULL);unlink(path);return !ok;}
