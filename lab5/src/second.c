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
        result += (sin(x) + sin(next)) * (next - x) / 2;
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
    double result = 1;
    for (int i = 1; i <= K; ++i) {
        double x = i;
        result *= (2 * x / (2 * x - 1)) * (2 * x / (2 * x + 1));
        if (i == K)
            break;
    }
    return (float)(2 * result);
}
