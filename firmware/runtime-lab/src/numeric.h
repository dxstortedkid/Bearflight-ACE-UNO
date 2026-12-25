/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#if LAB_MATH_RAM
#define MATH_HOT __attribute__((section(".ram_text")))
#else
#define MATH_HOT
#endif

/* All fixtures share a normalized [-1, 1] application domain. The integer
 * baseline stores signed thousandths; binary formats use the indicated LSB. */
#if LAB_MATH == 5
typedef float Scalar;
#elif LAB_MATH == 2
typedef int16_t Scalar;
#define SCALE 32768LL
#define TOP   INT16_MAX
#else
typedef int32_t Scalar;
#if LAB_MATH == 1
#define SCALE 1000LL
#define TOP   SCALE
#elif LAB_MATH == 3 || LAB_MATH == 6
#define SCALE 65536LL
#define TOP   SCALE
#elif LAB_MATH == 4
#define SCALE 2147483648LL
#define TOP   INT32_MAX
#else
#error Unknown arithmetic profile
#endif
#endif

#if LAB_MATH >= 5
#include <math.h>
typedef float Unit;
typedef float WideUnit;
#else
typedef Scalar Unit;
typedef int64_t WideUnit;
#endif

/* Products and the rounding offset fit in int64_t for the bounded inputs
 * below. The divisor is positive. Round halfway cases away from zero. */
#if LAB_MATH != 5
static inline int64_t rounded(int64_t x, int64_t d)
{
    return (x + (x < 0 ? -(d / 2) : d / 2)) / d;
}

static inline Scalar bounded(int64_t x)
{
    return (Scalar)(x > TOP ? TOP : (x < -SCALE ? -SCALE : x));
}

static inline Scalar encode(int32_t raw)
{
    return bounded(rounded(raw * SCALE, 16384));
}
#else
static inline Scalar bounded(float x)
{
    return x > 1.0f ? 1.0f : (x < -1.0f ? -1.0f : x);
}

static inline Scalar encode(int32_t raw)
{
    return bounded(raw / 16384.0f);
}
#endif

static inline Unit to_unit(Scalar x)
{
#if LAB_MATH == 6
    return (float)x / 65536.0f;
#else
    return x;
#endif
}

#if LAB_MATH < 5
/* Restoring square root, exactly 32 rounds. Round to the nearest integer. */
static inline uint64_t root(uint64_t x)
{
    uint64_t r = 0;
    for (uint64_t bit = UINT64_C(1) << 62; bit; bit >>= 2)
    {
        if (x >= r + bit)
        {
            x -= r + bit;
            r = (r >> 1) + bit;
        }
        else
            r >>= 1;
    }
    return r + (x > r);
}
#endif

/* Three sensor components or four tentative quaternion components.
 * The latter can slightly exceed unity before normalization. */
MATH_HOT static inline bool normalize(Unit *out, const WideUnit *v, unsigned n)
{
#if LAB_MATH >= 5
    float sum = 0;
    for (unsigned i = 0; i < n; ++i)
        sum += v[i] * v[i];
    if (!(sum > 0) || !isfinite(sum))
        return false;
    float inv = 1.0f / sqrtf(sum);
    for (unsigned i = 0; i < n; ++i)
        out[i] = v[i] * inv;
#else
    uint64_t sum = 0;
    for (unsigned i = 0; i < n; ++i)
    {
        if (v[i] > SCALE + SCALE / 8 || v[i] < -SCALE - SCALE / 8)
            return false;
        uint64_t term = (uint64_t)(v[i] * v[i]);
        if (UINT64_MAX - sum < term)
            return false;
        sum += term;
    }
    if (!sum)
        return false;
    int64_t length = (int64_t)root(sum);
    for (unsigned i = 0; i < n; ++i)
        out[i] = bounded(rounded(v[i] * SCALE, length));
#endif
    return true;
}
