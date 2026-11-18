#include "ipc.h"

#include <errno.h>
#include <stdio.h>
#include <unistd.h>

int write_all(int fd, const char *text, size_t size)
{
    while (size > 0) {
        ssize_t written = write(fd, text, size);
        if (written == -1 && errno == EINTR)
            continue;
        if (written <= 0) {
            if (written == 0)
                errno = EIO;
            perror("Не удалось записать данные в канал");
            return ERROR;
        }
        text += written;
        size -= (size_t)written;
    }
    return OK;
}

int read_status(int fd)
{
    unsigned char status;
    ssize_t count = read(fd, &status, 1);
    while (count == -1 && errno == EINTR)
        count = read(fd, &status, 1);
    if (count != 1) {
        if (count == 0)
            errno = EPIPE;
        perror("Не удалось получить ответ ребёнка");
        return ERROR;
    }
    return status;
}

int send_status(int status)
{
    char byte = (char)status;
    return write_all(STDOUT_FILENO, &byte, 1);
}

int close_fd(int *fd)
{
    if (*fd == -1)
        return OK;
    int result = close(*fd);
    *fd = -1;
    if (result == -1) {
        perror("Не удалось закрыть дескриптор");
        return ERROR;
    }
    return OK;
}

int close_pipes(int first[2], int second[2])
{
    int result = OK;
    for (int end = 0; end < 2; ++end) {
        if (close_fd(&first[end]) != OK)
            result = ERROR;
        if (close_fd(&second[end]) != OK)
            result = ERROR;
    }
    return result;
}
