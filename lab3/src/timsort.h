#ifndef TIMSORT_H
#define TIMSORT_H

#include <stddef.h>

int timsort(int *array, int *buffer, size_t length);
void merge_runs(int *array, int *buffer, size_t begin, size_t middle, size_t end);

#endif
