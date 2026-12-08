#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <semaphore.h>
#include <fcntl.h>
#include <errno.h>

struct Shared { sem_t ready; int words; };
static int wait_ready(sem_t *s) {
    int rc;
    do { rc = sem_wait(s); } while (rc == -1 && errno == EINTR);
    return rc;
}
static int wait_child(pid_t child, int *status) {
    pid_t rc;
    do { rc = waitpid(child, status, 0); } while (rc == -1 && errno == EINTR);
    return rc == child ? 0 : -1;
}
int main(void) {
    char directory[] = "/tmp/os-lab-shm-XXXXXX";
    int cwd = -1, file = -1, id = -1, status = 0, initialized = 0, ok = 0;
    pid_t child = -1;
    struct Shared *data = (void *)-1, *reader = (void *)-1;
    cwd = open(".", O_RDONLY);
    if (cwd < 0 || !mkdtemp(directory)) goto done;
    if (chdir(directory)) goto remove_directory;
    file = open("shmfile", O_CREAT | O_EXCL | O_RDWR, 0600);
    if (file < 0) goto restore;
    close(file);
    key_t key = ftok("shmfile", 65);
    if (key == (key_t)-1) goto remove_file;
    id = shmget(key, 1024, 0666 | IPC_CREAT);
    if (id < 0) goto remove_file;
    data = shmat(id, NULL, 0);
    if (data == (void *)-1) goto remove_segment;
    if (sem_init(&data->ready, 1, 0)) goto detach;
    initialized = 1;
    child = fork();
    if (child == 0) {
        data->words = 4; /* declared shared payload */
        int rc = sem_post(&data->ready);
        shmdt(data);
        _exit(rc != 0);
    }
    if (child < 0) goto destroy;
    /* Reader looks up and attaches using the same key, without IPC_CREAT. */
    int reader_id = shmget(key, 1024, 0666);
    if (reader_id < 0) goto join;
    reader = shmat(reader_id, NULL, 0);
    if (reader == (void *)-1) goto join;
    if (wait_ready(&reader->ready)) goto join;
    printf("shared result words=%d parent=%d child=%d\n", reader->words, getpid(), child);
    ok = reader->words == 4;
join:
    if (wait_child(child, &status)) ok = 0;
    if (!WIFEXITED(status) || WEXITSTATUS(status)) ok = 0;
destroy:
    if (initialized) sem_destroy(&data->ready);
    if (reader != (void *)-1) shmdt(reader);
detach:
    shmdt(data);
remove_segment:
    shmctl(id, IPC_RMID, NULL);
remove_file:
    unlink("shmfile");
restore:
    if (fchdir(cwd)) ok = 0;
remove_directory:
    rmdir(directory);
done:
    if (cwd >= 0) close(cwd);
    return !ok;
}
