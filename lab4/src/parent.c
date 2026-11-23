#include "ipc.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

char *read_filename(void)
{
    char *filename = NULL;
    size_t capacity = 0;
    printf("Введите имя выходного файла:\n");
    ssize_t length = getline(&filename, &capacity, stdin);
    if (length == -1) {
        if (feof(stdin) == 0)
            perror("Не удалось прочитать имя файла");
        else
            fprintf(stderr, "Имя файла не введено\n");
        free(filename);
        return NULL;
    }
    if (filename[length - 1] == '\n') {
        --length;
        filename[length] = '\0';
    }
    return filename;
}

int request(int fd, pid_t child, const char *line, size_t length)
{
    size_t size = sizeof(struct message) + length + 1;
    if (ftruncate(fd, (off_t)size) == -1) {
        perror("Не удалось изменить размер файла команды");
        return ERROR;
    }
    struct message *message = map_file(fd, &size);
    if (message == NULL)
        return ERROR;
    message->command = STOP;
    if (line != NULL) {
        message->command = LINE;
        memcpy(message->text, line, length);
    }
    message->text[length] = '\0';
    message->status = BUSY;
    if (close_mapping(message, size) != OK)
        return ERROR;
    if (kill(child, SIGUSR1) == -1) {
        perror("Не удалось уведомить ребёнка");
        return ERROR;
    }
    return receive_reply(fd);
}

int create_mapping_file(void)
{
    char path[] = "/tmp/lab4-XXXXXX";
    int fd = mkstemp(path);
    if (fd == -1) {
        perror("Не удалось создать временный файл");
        return -1;
    }
    if (unlink(path) == -1) {
        perror("Не удалось удалить имя временного файла");
        close_file(fd);
        if (unlink(path) == -1)
            perror("Не удалось удалить временный файл при завершении");
        return -1;
    }
    if (ftruncate(fd, sizeof(struct message)) == -1) {
        perror("Не удалось задать размер файла");
        close_file(fd);
        return -1;
    }
    size_t size;
    struct message *message = map_file(fd, &size);
    if (message == NULL) {
        close_file(fd);
        return -1;
    }
    message->status = BUSY;
    if (close_mapping(message, size) != OK) {
        close_file(fd);
        return -1;
    }
    return fd;
}

int send_commands(int fd, pid_t child)
{
    if (feof(stdin) != 0)
        return request(fd, child, NULL, 0);
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    int result = OK;
    while ((length = getline(&line, &capacity, stdin)) != -1) {
        result = request(fd, child, line, (size_t)length);
        if (result != OK)
            break;
    }
    free(line);
    if (length == -1 && feof(stdin) == 0) {
        perror("Не удалось прочитать строку");
        return ERROR;
    }
    if (result != OK)
        return result;
    return request(fd, child, NULL, 0);
}

int wait_child(pid_t child, int result)
{
    if (result == ERROR) {
        if (kill(child, SIGTERM) == -1 && errno != ESRCH)
            perror("Не удалось завершить ребёнка");
    }
    int status;
    pid_t waited = waitpid(child, &status, 0);
    while (waited == -1 && errno == EINTR)
        waited = waitpid(child, &status, 0);
    if (waited == -1) {
        perror("Не удалось дождаться ребёнка");
        return ERROR;
    }
    if (WIFEXITED(status) == 0) {
        fprintf(stderr, "Ребёнок завершился аварийно\n");
        return ERROR;
    }
    if (result != OK)
        return result;
    return WEXITSTATUS(status);
}

int main(void)
{
    if (block_signals() != OK)
        return ERROR;
    char *filename = read_filename();
    if (filename == NULL)
        return ERROR;
    int fd = create_mapping_file();
    if (fd == -1) {
        free(filename);
        return ERROR;
    }
    char fd_text[32];
    int count = snprintf(fd_text, sizeof(fd_text), "%d", fd);
    if (count < 0 || (size_t)count >= sizeof(fd_text)) {
        fprintf(stderr, "Не удалось преобразовать дескриптор файла в строку\n");
        free(filename);
        close_file(fd);
        return ERROR;
    }
    pid_t child = fork();
    if (child == -1) {
        perror("Не удалось создать ребёнка");
        free(filename);
        close_file(fd);
        return ERROR;
    }
    if (child == 0) {
        execl("./child", "child", fd_text, filename, (char *)NULL);
        perror("Не удалось запустить ребёнка");
        _exit(ERROR);
    }
    free(filename);
    printf("Родитель PID=%ld, ребёнок PID=%ld\n", (long)getpid(), (long)child);
    int result = receive_reply(fd);
    if (result == OK)
        result = send_commands(fd, child);
    result = wait_child(child, result);
    if (close_file(fd) != OK)
        result = ERROR;
    return result;
}
