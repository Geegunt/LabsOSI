#include "interface.h"
#include <errno.h>
#include <math.h>

float SinIntegral(float A, float B, float e)
{
    if (!isfinite(A) || !isfinite(B) || !isfinite(e) || A > B || e <= 0) {
        errno = EINVAL;
        return NAN;
    }
    double result = 0;
    double x = A;
    while (x < B) {
        double next = fmin(x + e, B);
        if (next <= x) {
            errno = ERANGE;
            return NAN;
        }
        result += sin(x) * (next - x);
        x = next;
    }
    return (float)result;
}

float Pi(int K)
{
    if (K <= 0) {
        errno = EINVAL;
        return NAN;
    }
    double result = 0;
    for (int i = 0; i < K; ++i) {
        double term = 1.0 / (2.0 * i + 1);
        if (i % 2 == 0)
            result += term;
        else
            result -= term;
    }
    return (float)(4 * result);
}
