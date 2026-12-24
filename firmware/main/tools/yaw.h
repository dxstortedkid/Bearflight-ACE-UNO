/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "tune_cfg.h"

/* Host comparison only. Keep the fractional angle when the heading wraps. */
typedef struct
{
    q16_t deg;
    int32_t remainder;
} YawCarry;

static inline void yaw_reset(YawCarry *y)
{
    *y = (YawCarry){0};
}

/* Return the unwrapped increment. Each instance uses one denominator until reset. */
static inline q16_t yaw_add(YawCarry *y, int64_t numerator, int32_t denominator)
{
    int64_t sum = numerator + y->remainder;
    q16_t step = (q16_t)(sum / denominator);
    int32_t rem = (int32_t)(sum % denominator);
    int32_t twice = 2 * (rem < 0 ? -rem : rem);
    /* Nearest even final angle: a half-code followed by zero rate stays still. */
    if (twice > denominator || (twice == denominator && (y->deg + step) % 2))
    {
        int32_t sign = rem < 0 ? -1 : 1;
        step += sign;
        rem -= sign * denominator;
    }
    y->remainder = rem;
    y->deg += step;
    if (y->deg > Q16_FROM_INT(180))
        y->deg -= Q16_FROM_INT(360);
    else if (y->deg <= -Q16_FROM_INT(180))
        y->deg += Q16_FROM_INT(360);
    return step;
}

static inline q16_t yaw_fixed_dt(YawCarry *y, q16_t rate)
{
    return yaw_add(y, (int64_t)rate * LOOP_DT_Q16, Q16_ONE);
}

static inline q16_t yaw_nominal_dt(YawCarry *y, q16_t rate)
{
    return yaw_add(y, rate, LOOP_FREQ_HZ);
}
