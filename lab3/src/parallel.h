#ifndef PARALLEL_H
#define PARALLEL_H

#include <stddef.h>

int parallel_timsort(int *array, size_t length, size_t limit, int show_threads);

#endif
