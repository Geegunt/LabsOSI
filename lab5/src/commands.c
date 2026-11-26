#include "commands.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

const char *skip_spaces(const char *text)
{
    while (isspace((unsigned char)*text))
        ++text;
    return text;
}

int execute(const char *line, struct library functions)
{
    line = skip_spaces(line);
    char command = *line;
    if (command < '0' || command > '2' ||
        (line[1] != '\0' && !isspace((unsigned char)line[1]))) {
        fprintf(stderr, "Неизвестная команда\n");
        return 1;
    }
    line = skip_spaces(line + 1);
    if (command == '0') {
        if (*line != '\0') {
            fprintf(stderr, "У команды 0 нет аргументов\n");
            return 1;
        }
        return 2;
    }
    char *end;
    float result;
    if (command == '1') {
        float arguments[3];
        for (int i = 0; i < 3; ++i) {
            errno = 0;
            arguments[i] = strtof(line, &end);
            if (end == line || errno == ERANGE || !isfinite(arguments[i]) ||
                (*end != '\0' && !isspace((unsigned char)*end))) {
                fprintf(stderr, "Ожидаются три конечных числа: A B шаг\n");
                return 1;
            }
            line = skip_spaces(end);
        }
        if (*line != '\0') {
            fprintf(stderr, "Лишние аргументы\n");
            return 1;
        }
        result = functions.integral(arguments[0], arguments[1], arguments[2]);
    } else {
        errno = 0;
        long length = strtol(line, &end, 10);
        if (end == line || errno == ERANGE || *skip_spaces(end) != '\0' ||
            length <= 0 || length > INT_MAX) {
            fprintf(stderr, "Длина ряда должна быть положительным целым\n");
            return 1;
        }
        result = functions.pi((int)length);
    }
    if (!isfinite(result)) {
        perror("Не удалось выполнить вычисление");
        return 1;
    }
    if (printf("Результат: %.9g\n", result) < 0 || fflush(stdout) == EOF) {
        perror("Не удалось вывести результат");
        return 1;
    }
    return 0;
}
