#include "parallel.h"

#include <errno.h>
#include <limits.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

void fill_array(int *array, size_t length, int pattern)
{
    unsigned state = 42;
    for (size_t i = 0; i < length; ++i) {
        state = state * 1664525u + 1013904223u;
        if (pattern == 1)
            array[i] = (int)i;
        else if (pattern == 2)
            array[i] = (int)(length - i - 1);
        else if (pattern == 3) {
            if (i % 256 == 0)
                array[i] = (int)(state % 10000) * 256;
            else
                array[i] = array[i - 1] + 1;
        } else {
            array[i] = (int)(state % INT_MAX);
        }
    }
}

int generate_input(const char *text)
{
    char *end;
    errno = 0;
    unsigned long length = strtoul(text, &end, 10);
    if (*text == '-' || end == text || *end != '\0' || errno == ERANGE ||
        length > INT_MAX || length > SIZE_MAX / sizeof(int)) {
        fprintf(stderr, "Неверный размер массива\n");
        return 1;
    }
    size_t capacity = (size_t)length;
    if (capacity == 0)
        capacity = 1;
    int *array = malloc(capacity * sizeof(int));
    if (array == NULL) {
        perror("Не удалось выделить память для входных данных");
        return 1;
    }
    fill_array(array, (size_t)length, 0);
    int result = 0;
    if (printf("%lu\n", length) < 0)
        result = 1;
    for (size_t i = 0; i < length && result == 0; ++i) {
        if (printf("%d\n", array[i]) < 0)
            result = 1;
    }
    if (fflush(stdout) == EOF)
        result = 1;
    if (result != 0)
        perror("Не удалось вывести входные данные");
    free(array);
    return result;
}

int measure_case(int pattern, size_t length)
{
    const char *titles[] = {"Случайный массив", "Отсортированный массив",
                            "Обратный порядок", "Массив с сериями"};
    size_t limits[] = {1, 2, 4, 8};
    int *original = malloc(length * sizeof(int));
    int *array = malloc(length * sizeof(int));
    if (original == NULL || array == NULL) {
        perror("Не удалось выделить память для измерений");
        free(array);
        free(original);
        return 1;
    }
    fill_array(original, length, pattern);
    if (printf("\n%s, элементов: %zu\n"
               "| Потоки | Время, мс    | Ускорение | Эффективность |\n"
               "|--------|--------------|-----------|---------------|\n",
               titles[pattern], length) < 0 || fflush(stdout) == EOF) {
        perror("Не удалось вывести заголовок таблицы");
        free(array);
        free(original);
        return 1;
    }
    double baseline = 0;
    for (size_t p = 0; p < 4; ++p) {
        double samples[3];
        for (int repeat = 0; repeat < 4; ++repeat) {
            for (size_t i = 0; i < length; ++i)
                array[i] = original[i];
            struct timespec start;
            struct timespec end;
            if (clock_gettime(CLOCK_MONOTONIC, &start) == -1) {
                perror("Не удалось получить время");
                free(array);
                free(original);
                return 1;
            }
            if (parallel_timsort(array, length, limits[p], 0) != 0) {
                free(array);
                free(original);
                return 1;
            }
            if (clock_gettime(CLOCK_MONOTONIC, &end) == -1) {
                perror("Не удалось получить время");
                free(array);
                free(original);
                return 1;
            }
            if (repeat > 0) {
                double seconds = (double)(end.tv_sec - start.tv_sec) +
                                 (end.tv_nsec - start.tv_nsec) / 1e9;
                samples[repeat - 1] = seconds;
            }
        }
        for (int i = 0; i < 2; ++i) {
            for (int j = i + 1; j < 3; ++j) {
                if (samples[i] > samples[j]) {
                    double value = samples[i];
                    samples[i] = samples[j];
                    samples[j] = value;
                }
            }
        }
        if (p == 0)
            baseline = samples[1];
        double speedup = baseline / samples[1];
        if (printf("| %6zu | %12.6f | %8.2fx | %12.2f%% |\n",
                   limits[p], samples[1] * 1000, speedup,
                   speedup / limits[p] * 100) < 0 || fflush(stdout) == EOF) {
            perror("Не удалось вывести строку таблицы");
            free(array);
            free(original);
            return 1;
        }
    }
    free(array);
    free(original);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "--input") == 0)
        return generate_input(argv[2]);
    if (argc != 1) {
        fprintf(stderr, "Запуск: ./experiment [--input N]\n");
        return 1;
    }
    int result = 0;
    size_t sizes[] = {10000, 500000, 4000000};
    for (int pattern = 0; pattern < 4 && result == 0; ++pattern) {
        for (size_t i = 0; i < 3 && result == 0; ++i)
            result = measure_case(pattern, sizes[i]);
    }
    if (result == 0) {
        if (puts("Исследование завершено: 48 конфигураций, 144 измерения.") == EOF || fflush(stdout) == EOF) {
            perror("Не удалось вывести сообщение о завершении");
            return 1;
        }
    }
    return result;
}
