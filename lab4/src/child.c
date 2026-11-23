#include "ipc.h"

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

int process_line(char *line, FILE *output)
{
    float result = 0;
    int first = 1;
    while (*line != '\0') {
        while (isspace((unsigned char)*line))
            ++line;
        if (*line == '\0')
            break;
        char *end;
        errno = 0;
        float number = strtof(line, &end);
        if (end == line || errno == ERANGE) {
            fprintf(stderr, "Не удалось прочитать число float\n");
            return ERROR;
        }
        if (first) {
            result = number;
            first = 0;
        } else {
            if (number == 0.0f) {
                fprintf(stderr, "Деление на ноль\n");
                return DIVISION_BY_ZERO;
            }
            result /= number;
        }
        line = end;
    }
    if (first) {
        fprintf(stderr, "В строке нет чисел\n");
        return ERROR;
    }
    if (fprintf(output, "%.9g\n", result) < 0 || fflush(output) == EOF) {
        perror("Не удалось записать результат в файл");
        return ERROR;
    }
    return OK;
}

int process_commands(int fd, pid_t parent, FILE *output)
{
    while (1) {
        if (wait_signal(SIGUSR1, 0) != OK)
            return ERROR;
        size_t size;
        struct message *message = map_file(fd, &size);
        if (message == NULL)
            return ERROR;
        int stop = message->command == STOP;
        int result = OK;
        if (stop == 0)
            result = process_line(message->text, output);
        if (close_mapping(message, size) != OK)
            return ERROR;
        if (stop || result != OK)
            return result;
        if (reply(fd, OK, parent) != OK)
            return ERROR;
    }
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "Запуск: child ДЕСКРИПТОР ФАЙЛ_РЕЗУЛЬТАТОВ\n");
        return ERROR;
    }
    char *end;
    errno = 0;
    long number = strtol(argv[1], &end, 10);
    if (end == argv[1] || *end != '\0' || errno == ERANGE || number < 0 || number > INT_MAX) {
        fprintf(stderr, "Неверный дескриптор отображаемого файла\n");
        return ERROR;
    }
    int fd = (int)number;
    pid_t parent = getppid();
    if (parent <= 1 || block_signals() != OK) {
        close_file(fd);
        return ERROR;
    }
    printf("Ребёнок PID=%ld, родитель PID=%ld\n", (long)getpid(), (long)parent);
    int result = ERROR;
    FILE *output = fopen(argv[2], "w");
    if (output == NULL) {
        perror("Не удалось открыть выходной файл");
    } else {
        if (reply(fd, OK, parent) == OK)
            result = process_commands(fd, parent, output);
        if (fclose(output) == EOF) {
            perror("Не удалось закрыть выходной файл");
            result = ERROR;
        }
    }
    if (reply(fd, result, parent) != OK)
        result = ERROR;
    if (close_file(fd) != OK)
        result = ERROR;
    return result;
}
