#ifndef IPC_H
#define IPC_H

#include <stddef.h>
#include <sys/types.h>

#define BUSY -1
#define OK 0
#define ERROR 1
#define DIVISION_BY_ZERO 2

#define STOP 0
#define LINE 1

struct message {
    int command;
    int status;
    char text[];
};

int block_signals(void);
int wait_signal(int signal_number, int watch_child);
struct message *map_file(int fd, size_t *size);
int close_mapping(struct message *message, size_t size);
int close_file(int fd);
int reply(int fd, int status, pid_t parent);
int receive_reply(int fd);

#endif
