#include "ipc.h"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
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

int exchange_commands(int command_fd, int reply_fd)
{
    int result = read_status(reply_fd);
    if (result != OK)
        return result;
    if (feof(stdin) != 0)
        return OK;

    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    while ((length = getline(&line, &capacity, stdin)) != -1) {
        result = write_all(command_fd, line, (size_t)length);
        if (result != OK)
            break;
        if (line[length - 1] != '\n') {
            result = write_all(command_fd, "\n", 1);
            if (result != OK)
                break;
        }
        result = read_status(reply_fd);
        if (result != OK)
            break;
    }
    if (length == -1 && feof(stdin) == 0) {
        perror("Не удалось прочитать команду");
        result = ERROR;
    }
    free(line);
    return result;
}

int wait_child(pid_t child, int result)
{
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
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("Не удалось настроить SIGPIPE");
        return ERROR;
    }
    char *filename = read_filename();
    if (filename == NULL)
        return ERROR;

    int to_child[2] = {-1, -1};
    int to_parent[2] = {-1, -1};
    if (pipe(to_child) == -1 || pipe(to_parent) == -1) {
        perror("Не удалось создать канал");
        free(filename);
        close_pipes(to_child, to_parent);
        return ERROR;
    }
    pid_t child = fork();
    if (child == -1) {
        perror("Не удалось создать ребёнка");
        free(filename);
        close_pipes(to_child, to_parent);
        return ERROR;
    }
    if (child == 0) {
        if (dup2(to_child[0], STDIN_FILENO) == -1 ||
            dup2(to_parent[1], STDOUT_FILENO) == -1) {
            perror("Не удалось перенаправить потоки ребёнка");
            _exit(ERROR);
        }
        if (close_pipes(to_child, to_parent) != OK)
            _exit(ERROR);
        execl("./child", "child", filename, (char *)NULL);
        perror("Не удалось запустить ребёнка");
        _exit(ERROR);
    }
    free(filename);
    printf("Родитель PID=%ld, ребёнок PID=%ld\n", (long)getpid(), (long)child);
    int first_closed = close_fd(&to_child[0]);
    int second_closed = close_fd(&to_parent[1]);
    int result = ERROR;
    if (first_closed == OK && second_closed == OK)
        result = exchange_commands(to_child[1], to_parent[0]);
    if (close_pipes(to_child, to_parent) != OK)
        result = ERROR;
    return wait_child(child, result);
}
