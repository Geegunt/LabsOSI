#include "ipc.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

int block_signals(void)
{
    sigset_t set;
    if (sigemptyset(&set) == -1 || sigaddset(&set, SIGUSR1) == -1 ||
        sigaddset(&set, SIGUSR2) == -1 || sigaddset(&set, SIGCHLD) == -1 ||
        sigprocmask(SIG_BLOCK, &set, NULL) == -1) {
        perror("Не удалось заблокировать сигналы");
        return ERROR;
    }
    return OK;
}

int wait_signal(int signal_number, int watch_child)
{
    sigset_t set;
    if (sigemptyset(&set) == -1 || sigaddset(&set, signal_number) == -1 ||
        (watch_child && sigaddset(&set, SIGCHLD) == -1)) {
        perror("Не удалось подготовить набор сигналов");
        return ERROR;
    }
    int received;
    int error = sigwait(&set, &received);
    if (error != 0) {
        errno = error;
        perror("Не удалось дождаться сигнала");
        return ERROR;
    }
    return OK;
}

struct message *map_file(int fd, size_t *size)
{
    struct stat info;
    if (fstat(fd, &info) == -1) {
        perror("Не удалось получить размер файла");
        return NULL;
    }
    if (info.st_size < (off_t)sizeof(struct message)) {
        fprintf(stderr, "В отображаемом файле нет заголовка\n");
        return NULL;
    }
    *size = (size_t)info.st_size;
    struct message *message = mmap(NULL, *size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (message == MAP_FAILED) {
        perror("Не удалось отобразить файл в память");
        return NULL;
    }
    return message;
}

int close_mapping(struct message *message, size_t size)
{
    if (munmap(message, size) == -1) {
        perror("Не удалось снять отображение файла");
        return ERROR;
    }
    return OK;
}

int close_file(int fd)
{
    if (close(fd) == -1) {
        perror("Не удалось закрыть отображаемый файл");
        return ERROR;
    }
    return OK;
}

int reply(int fd, int status, pid_t parent)
{
    size_t size;
    struct message *message = map_file(fd, &size);
    if (message == NULL)
        return ERROR;
    message->status = status;
    if (close_mapping(message, size) != OK)
        return ERROR;
    if (kill(parent, SIGUSR2) == -1) {
        perror("Не удалось уведомить родителя");
        return ERROR;
    }
    return OK;
}

int receive_reply(int fd)
{
    if (wait_signal(SIGUSR2, 1) != OK)
        return ERROR;
    size_t size;
    struct message *message = map_file(fd, &size);
    if (message == NULL)
        return ERROR;
    int status = message->status;
    if (close_mapping(message, size) != OK)
        return ERROR;
    if (status == BUSY) {
        fprintf(stderr, "Ребёнок завершился без ответа\n");
        return ERROR;
    }
    return status;
}
