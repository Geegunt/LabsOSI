CC = gcc
CPPFLAGS = -D_POSIX_C_SOURCE=200809L
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror
LDLIBS = -lzmq

.PHONY: all clean
all: controller worker
controller: controller.c ipc.c ipc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) controller.c ipc.c -o $@ $(LDLIBS)
worker: worker.c ipc.c ipc.h
	$(CC) $(CPPFLAGS) $(CFLAGS) worker.c ipc.c -o $@ $(LDLIBS)
clean:
	rm -f controller worker
