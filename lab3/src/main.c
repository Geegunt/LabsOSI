#include "parallel.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

int parse_size(const char *text, size_t maximum, size_t *value)
{
    char *end;
    errno = 0;
    unsigned long number = strtoul(text, &end, 10);
    if (*text == '-' || end == text || *end != '\0' ||
        errno == ERANGE || number > maximum)
        return 1;
    *value = (size_t)number;
    return 0;
}

int *read_array(size_t *length)
{
    char text[64];
    if (scanf("%63s", text) != 1 || parse_size(text, SIZE_MAX / sizeof(int), length) != 0) {
        fprintf(stderr, "Не удалось прочитать размер массива\n");
        return NULL;
    }
    size_t capacity = *length;
    if (capacity == 0)
        capacity = 1;
    int *array = malloc(capacity * sizeof(int));
    if (array == NULL) {
        perror("Не удалось выделить память для массива");
        return NULL;
    }
    for (size_t i = 0; i < *length; ++i) {
        if (scanf("%63s", text) != 1) {
            fprintf(stderr, "Не удалось прочитать элемент %zu\n", i);
            free(array);
            return NULL;
        }
        char *end;
        errno = 0;
        long value = strtol(text, &end, 10);
        if (end == text || *end != '\0' || errno == ERANGE || value < INT_MIN || value > INT_MAX) {
            fprintf(stderr, "Неверное целое число в позиции %zu\n", i);
            free(array);
            return NULL;
        }
        array[i] = (int)value;
    }
    int extra = scanf("%63s", text);
    if (extra != EOF || feof(stdin) == 0) {
        fprintf(stderr, "Лишние данные или ошибка чтения\n");
        free(array);
        return NULL;
    }
    return array;
}

int print_array(const int *array, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        if (i > 0 && putchar(' ') == EOF)
            return 1;
        if (printf("%d", array[i]) < 0)
            return 1;
    }
    if (putchar('\n') == EOF || fflush(stdout) == EOF)
        return 1;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3 || strcmp(argv[1], "--threads") != 0) {
        fprintf(stderr, "Запуск: ./lab3 --threads N\n");
        return 1;
    }
    size_t limit;
    if (parse_size(argv[2], SIZE_MAX, &limit) != 0 || limit == 0) {
        fprintf(stderr, "Число потоков должно быть положительным целым\n");
        return 1;
    }
    size_t length;
    int *array = read_array(&length);
    if (array == NULL)
        return 1;

    if (printf("Процесс PID=%ld, главный поток TID=%ld\n", (long)getpid(), (long)gettid()) < 0) {
        perror("Не удалось вывести PID/TID");
        free(array);
        return 1;
    }
    struct timespec start;
    struct timespec end;
    if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
        perror("Не удалось получить время");
        free(array);
        return 1;
    }
    if (parallel_timsort(array, length, limit, 1) != 0) {
        free(array);
        return 1;
    }
    if (clock_gettime(CLOCK_MONOTONIC, &end) == -1) {
        perror("Не удалось получить время");
        free(array);
        return 1;
    }
    if (printf("Результат:\n") < 0) {
        perror("Не удалось вывести результат");
        free(array);
        return 1;
    }
    if (print_array(array, length) != 0) {
        perror("Не удалось вывести массив");
        free(array);
        return 1;
    }
    free(array);
    double seconds = (double)(end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
    if (printf("Время: %.9f с\n", seconds) < 0 || fflush(stdout) == EOF) {
        perror("Не удалось вывести время");
        return 1;
    }
    return 0;
}
