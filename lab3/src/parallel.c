#include "parallel.h"
#include "timsort.h"

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

struct task {
    int *array;
    int *buffer;
    size_t begin;
    size_t end;
    int show_threads;
    int error;
};

void *sort_part(void *argument)
{
    struct task *task = argument;
    if (task->show_threads) {
        if (printf("Поток PID=%ld TID=%ld: элементы [%zu, %zu)\n",
                   (long)getpid(), (long)gettid(), task->begin, task->end) < 0) {
            perror("Не удалось вывести PID/TID");
            task->error = 1;
            return NULL;
        }
    }
    int error = timsort(task->array + task->begin, task->buffer + task->begin,
                        task->end - task->begin);
    if (error != 0) {
        fprintf(stderr, "Ошибка TimSort: %s\n", strerror(error));
        task->error = 1;
    }
    return NULL;
}

int parallel_timsort(int *array, size_t length, size_t limit, int show_threads)
{
    if (length < 2)
        return 0;
    size_t parts = limit;
    if (parts > length)
        parts = length;

    int *buffer = malloc(length * sizeof(int));
    struct task *tasks = calloc(parts, sizeof(struct task));
    pthread_t *threads = calloc(parts, sizeof(pthread_t));
    if (buffer == NULL || tasks == NULL || threads == NULL) {
        perror("Не удалось выделить память для сортировки");
        free(threads);
        free(tasks);
        free(buffer);
        return 1;
    }

    size_t begin = 0;
    for (size_t i = 0; i < parts; ++i) {
        size_t part_size = length / parts;
        if (i < length % parts)
            ++part_size;
        tasks[i].array = array;
        tasks[i].buffer = buffer;
        tasks[i].begin = begin;
        tasks[i].end = begin + part_size;
        tasks[i].show_threads = show_threads;
        begin += part_size;
    }

    size_t started = 0;
    int result = 0;
    for (size_t i = 1; i < parts; ++i) {
        int error = pthread_create(&threads[started], NULL, sort_part, &tasks[i]);
        if (error != 0) {
            fprintf(stderr, "Не удалось создать поток: %s\n", strerror(error));
            result = 1;
            break;
        }
        ++started;
    }
    if (result == 0)
        sort_part(&tasks[0]);
    for (size_t i = 0; i < started; ++i) {
        int error = pthread_join(threads[i], NULL);
        if (error != 0) {
            fprintf(stderr, "Не удалось дождаться потока: %s\n", strerror(error));
            exit(1);
        }
    }
    for (size_t i = 0; i < parts; ++i) {
        if (tasks[i].error != 0)
            result = 1;
    }

    if (result == 0) {
        for (size_t width = 1; width < parts; width *= 2) {
            for (size_t i = 0; i + width < parts; i += 2 * width) {
                size_t end = i + 2 * width;
                if (end > parts)
                    end = parts;
                merge_runs(array, buffer, tasks[i].begin,
                           tasks[i + width].begin, tasks[end - 1].end);
            }
        }
    }
    free(threads);
    free(tasks);
    free(buffer);
    return result;
}
