#ifndef IPC_H
#define IPC_H

#include <stddef.h>

#define OK 0
#define ERROR 1
#define DIVISION_BY_ZERO 2

int write_all(int fd, const char *text, size_t size);
int read_status(int fd);
int send_status(int status);
int close_fd(int *fd);
int close_pipes(int first[2], int second[2]);

#endif
