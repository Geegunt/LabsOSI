#include "commands.h"
#include "interface.h"
#include <stdio.h>
#include <stdlib.h>

int main(void)
{
    struct library functions = {SinIntegral, Pi};
    char *line = NULL;
    size_t capacity = 0;
    int result = 0;
    while (getline(&line, &capacity, stdin) != -1) {
        result = execute(line, functions);
        if (result == 2) {
            fprintf(stderr, "Переключение доступно только в программе 2\n");
            result = 1;
        }
        if (result != 0)
            break;
    }
    if (feof(stdin) == 0 && result == 0) {
        perror("Не удалось прочитать команду");
        result = 1;
    }
    free(line);
    return result;
}
