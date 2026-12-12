#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>
#include <ctype.h>

static int send_all(int fd, const void *buf, size_t len) {
    const char *p = buf;
    while (len) {
        ssize_t n = write(fd, p, len);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return -1;
        p += n;
        len -= n;
    }
    return 0;
}

static int count_words(int input, int output) {
    char buf[256];
    int words = 0, inside = 0;
    for (;;) {
        ssize_t n = read(input, buf, sizeof buf);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) return 1;
        if (n == 0) break;
        for (ssize_t i = 0; i < n; i++) {
            int now = isalnum((unsigned char)buf[i]) != 0;
            if (now && !inside) words++;
            inside = now;
        }
    }
    return send_all(output, &words, sizeof words) != 0;
}

int main(void) {
    int in[2], out[2], status;
    if (pipe(in) || pipe(out)) {
        perror("pipe");
        return 1;
    }
    pid_t pid = fork();
    if (pid < 0) {
        perror("fork");
        return 1;
    }
    if (pid == 0) {
        close(in[1]);
        close(out[0]);
        printf("child pid=%d parent=%d\n", getpid(), getppid());
        int rc = count_words(in[0], out[1]);
        close(in[0]);
        close(out[1]);
        return rc;
    }

    close(in[0]);
    close(out[1]);
    printf("parent pid=%d child=%d\n", getpid(), pid);
    const char chunk[] = "Hello from parent chunk";
    int send_failed = send_all(in[1], chunk, sizeof chunk - 1);
    close(in[1]);

    int words = 0;
    size_t got = 0;
    while (got < sizeof words) {
        ssize_t n = read(out[0], (char *)&words + got, sizeof words - got);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        got += n;
    }
    close(out[0]);

    pid_t waited;
    do {
        waited = waitpid(pid, &status, 0);
    } while (waited == -1 && errno == EINTR);
    if (waited == -1) {
        perror("waitpid");
        return 1;
    }
    printf("pipe result words=%d\n", words);
    return send_failed || got != sizeof words || words != 4 ||
           !WIFEXITED(status) || WEXITSTATUS(status);
}
