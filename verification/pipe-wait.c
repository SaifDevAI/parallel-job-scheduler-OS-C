/* Link the demo with -Wl,--wrap=waitpid to exercise both error paths. */
#include <errno.h>
#include <stdlib.h>
#include <sys/wait.h>

pid_t __real_waitpid(pid_t pid, int *status, int options);

static int reaped;

static void require_reaped(void) {
    if (!reaped) abort();
}

pid_t __wrap_waitpid(pid_t pid, int *status, int options) {
    static int calls;
    if (++calls == 1) {
        if (!getenv("PIPE_WAIT_ERROR")) atexit(require_reaped);
        errno = getenv("PIPE_WAIT_ERROR") ? ECHILD : EINTR;
        return -1;
    }
    if (getenv("PIPE_WAIT_ERROR")) abort();
    pid_t result = __real_waitpid(pid, status, options);
    if (result == pid) reaped = 1;
    return result;
}
