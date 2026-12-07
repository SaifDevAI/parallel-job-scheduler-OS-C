CC=gcc
CFLAGS=-Wall -Wextra -std=c11 -pthread
DEMOS=os_core scheduler counter sem_demo deadlock pipe_demo shm_demo
all: $(DEMOS)
os_core scheduler counter sem_demo deadlock: %: %.c core.h
	$(CC) $(CFLAGS) -DDEMO $< -o $@
pipe_demo shm_demo: %: %.c
	$(CC) $(CFLAGS) -D_DEFAULT_SOURCE $< -o $@
clean:
	rm -f $(DEMOS)
