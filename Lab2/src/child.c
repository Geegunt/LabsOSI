#include "ipc.h"

#include <ctype.h>
#include <errno.h>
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

int process_commands(FILE *output)
{
    char *line = NULL;
    size_t capacity = 0;
    int result = OK;
    ssize_t length;
    while ((length = getline(&line, &capacity, stdin)) != -1) {
        result = process_line(line, output);
        if (result != OK)
            break;
        result = send_status(OK);
        if (result != OK)
            break;
    }
    if (length == -1 && feof(stdin) == 0) {
        perror("Не удалось прочитать команду ребёнка");
        result = ERROR;
    }
    free(line);
    return result;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Запуск: child ФАЙЛ_РЕЗУЛЬТАТОВ\n");
        return ERROR;
    }
    fprintf(stderr, "Ребёнок PID=%ld, родитель PID=%ld\n", (long)getpid(), (long)getppid());
    int result = ERROR;
    FILE *output = fopen(argv[1], "w");
    if (output == NULL) {
        perror("Не удалось открыть выходной файл");
    } else {
        if (send_status(OK) == OK)
            result = process_commands(output);
        if (fclose(output) == EOF) {
            perror("Не удалось закрыть выходной файл");
            result = ERROR;
        }
    }
    if (result != OK) {
        if (send_status(result) != OK)
            result = ERROR;
    }
    if (fclose(stdin) == EOF) {
        perror("Не удалось закрыть ввод ребёнка");
        result = ERROR;
    }
    if (fclose(stdout) == EOF) {
        perror("Не удалось закрыть вывод ребёнка");
        result = ERROR;
    }
    return result;
}
