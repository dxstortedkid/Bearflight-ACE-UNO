/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>
#include "compiler.h"

/* Signed Q16.16. Floating-point conversions are for constant expressions. */
typedef int32_t q16_t;
#define Q16_ONE           (65536L)
#define Q16_FROM_INT(x)   ((q16_t)((int32_t)(x) * 65536L))
#define Q16_FROM_FLOAT(x) ((q16_t)((x) * 65536.0))
#define Q16_TO_INT(x)     ((int32_t)((x) >> 16))

FORCE_INLINE q16_t q16_mul(q16_t a, q16_t b)
{
    return (q16_t)(((int64_t)a * (int64_t)b) >> 16);
}

FORCE_INLINE q16_t q16_abs(q16_t v)
{
    return v < 0 ? -v : v;
}

FORCE_INLINE q16_t q16_clamp(q16_t v, q16_t lo, q16_t hi)
{
    if (v < lo)
        return lo;
    if (v > hi)
        return hi;
    return v;
}
