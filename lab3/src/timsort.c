#include "timsort.h"

#include <errno.h>
#include <limits.h>
#include <string.h>

struct run {
    size_t base;
    size_t len;
};

size_t minrun(size_t n)
{
    size_t remainder = 0;
    while (n >= 64) {
        if (n % 2 != 0)
            remainder = 1;
        n = n / 2;
    }
    return n + remainder;
}

size_t gallop(const int *array, size_t n, int key, int inclusive)
{
    size_t lo = 0;
    size_t hi = 1;
    if (n == 0)
        hi = 0;
    while (hi < n && (array[hi - 1] < key ||
                     (inclusive && array[hi - 1] == key))) {
        lo = hi;
        if (hi > n / 2)
            hi = n;
        else
            hi = hi * 2;
    }
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (array[mid] < key || (inclusive && array[mid] == key))
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

void merge_runs(int *array, int *buffer, size_t lo, size_t mid, size_t hi)
{
    if (lo == mid || mid == hi || array[mid - 1] <= array[mid])
        return;
    size_t left = mid - lo;
    memcpy(buffer + lo, array + lo, left * sizeof(*array));
    size_t i = lo, j = mid, out = lo;
    unsigned left_wins = 0, right_wins = 0;
    while (i < mid && j < hi) {
        if (buffer[i] <= array[j]) {
            array[out] = buffer[i];
            ++out;
            ++i;
            ++left_wins;
            right_wins = 0;
        } else {
            array[out] = array[j];
            ++out;
            ++j;
            ++right_wins;
            left_wins = 0;
        }
        if (i == mid || j == hi)
            break;
        if (left_wins >= 7) {
            size_t count = gallop(buffer + i, mid - i, array[j], 1);
            memcpy(array + out, buffer + i, count * sizeof(*array));
            i += count;
            out += count;
            left_wins = 0;
        } else if (right_wins >= 7) {
            size_t count = gallop(array + j, hi - j, buffer[i], 0);
            memmove(array + out, array + j, count * sizeof(*array));
            j += count;
            out += count;
            right_wins = 0;
        }
    }
    if (i < mid)
        memcpy(array + out, buffer + i, (mid - i) * sizeof(*array));

}

size_t find_run(int *array, size_t n)
{
    if (n < 2)
        return n;
    size_t end = 2;
    if (array[1] < array[0]) {
        while (end < n && array[end] < array[end - 1])
            ++end;

        for (size_t i = 0, j = end - 1; i < j; ++i, --j) {
            int value = array[i];
            array[i] = array[j];
            array[j] = value;
        }
    } else {
        while (end < n && array[end] >= array[end - 1])
            ++end;
    }
    return end;
}

void binary_insertion(int *array, size_t sorted, size_t n)
{
    for (size_t i = sorted; i < n; ++i) {
        int value = array[i];
        size_t lo = 0, hi = i;
        while (lo < hi) {
            size_t mid = lo + (hi - lo) / 2;
            if (value < array[mid])
                hi = mid;
            else
                lo = mid + 1;
        }
        memmove(array + lo + 1, array + lo, (i - lo) * sizeof(*array));
        array[lo] = value;
    }
}

void merge_at(int *array, int *buffer, struct run *runs,
                     size_t *count, size_t index)
{
    size_t mid = runs[index + 1].base;
    size_t end = mid + runs[index + 1].len;
    merge_runs(array, buffer, runs[index].base, mid, end);
    runs[index].len += runs[index + 1].len;
    *count = *count - 1;
    for (size_t i = index + 1; i < *count; ++i)
        runs[i] = runs[i + 1];
}

int timsort(int *array, int *buffer, size_t n)
{
    if (n < 2)
        return 0;
    struct run runs[2 * sizeof(size_t) * CHAR_BIT];
    size_t count = 0, minimum = minrun(n);
    for (size_t base = 0; base < n;) {
        size_t length = find_run(array + base, n - base);
        size_t target = minimum;
        if (n - base < minimum)
            target = n - base;
        if (length < target) {
            binary_insertion(array + base, length, target);
            length = target;
        }
        if (count == sizeof(runs) / sizeof(runs[0]))
            return EOVERFLOW;
        runs[count].base = base;
        runs[count].len = length;
        ++count;
        base += length;

        while (count > 1) {
            size_t k = count - 2;
            if ((k > 0 && runs[k - 1].len <= runs[k].len + runs[k + 1].len) ||
                (k > 1 && runs[k - 2].len <= runs[k - 1].len + runs[k].len)) {
                if (k > 0 && runs[k - 1].len < runs[k + 1].len)
                    --k;
            } else if (runs[k].len > runs[k + 1].len) {
                break;
            }
            merge_at(array, buffer, runs, &count, k);
        }
    }
    while (count > 1) {
        size_t k = count - 2;
        if (k > 0 && runs[k - 1].len < runs[k + 1].len)
            --k;
        merge_at(array, buffer, runs, &count, k);
    }
    return 0;
}
