#include "commands.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void *load_library(int number, struct library *functions)
{
    const char *paths[] = {"./libfirst.so", "./libsecond.so"};
    void *handle = dlopen(paths[number], RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        fprintf(stderr, "Не удалось загрузить библиотеку: %s\n", dlerror());
        return NULL;
    }
    dlerror();
    void *integral = dlsym(handle, "SinIntegral");
    const char *error = dlerror();
    if (error == NULL) {
        memcpy(&functions->integral, &integral, sizeof(functions->integral));
        void *pi = dlsym(handle, "Pi");
        error = dlerror();
        if (error == NULL) {
            memcpy(&functions->pi, &pi, sizeof(functions->pi));
            return handle;
        }
    }
    fprintf(stderr, "Не удалось найти функцию: %s\n", error);
    if (dlclose(handle) != 0)
        fprintf(stderr, "Не удалось закрыть библиотеку: %s\n", dlerror());
    return NULL;
}

int main(void)
{
    int number = 0;
    struct library functions;
    void *handle = load_library(number, &functions);
    if (handle == NULL)
        return 1;
    char *line = NULL;
    size_t capacity = 0;
    int result = 0;
    while (getline(&line, &capacity, stdin) != -1) {
        result = execute(line, functions);
        if (result == 2) {
            if (dlclose(handle) != 0) {
                fprintf(stderr, "Не удалось закрыть библиотеку: %s\n", dlerror());
                handle = NULL;
                result = 1;
                break;
            }
            number = 1 - number;
            handle = load_library(number, &functions);
            if (handle == NULL) {
                result = 1;
                break;
            }
            if (printf("Выбрана реализация %d\n", number + 1) < 0 || fflush(stdout) == EOF) {
                perror("Не удалось вывести сообщение");
                result = 1;
                break;
            }
            result = 0;
        }
        if (result != 0)
            break;
    }
    if (feof(stdin) == 0 && result == 0) {
        perror("Не удалось прочитать команду");
        result = 1;
    }
    free(line);
    if (handle != NULL && dlclose(handle) != 0) {
        fprintf(stderr, "Не удалось закрыть библиотеку: %s\n", dlerror());
        result = 1;
    }
    return result;
}
