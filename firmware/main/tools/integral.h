/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "gyro.h"
#include "tune_cfg.h"

/* Host candidate for the current nominal gains: 0.35 = 7/20 and 0.25 = 5/20.
 * The remainder is in 1/10000 of one Q16.16 command code. */
enum
{
    I_RP = 7,
    I_YAW = 5,
    I_DEN = 20 * 500,
    I_ERROR_MAX = 65535 * GYRO_DPS_PER_COUNT_Q16 + 200 * Q16_ONE
};
_Static_assert(LOOP_FREQ_HZ == 500 && CFG_PID_RP_I == 0.35 && CFG_PID_YAW_I == 0.25 &&
                   CFG_PID_MAX_RATE_DPS <= 200 && CFG_PID_MAX_YAW_DPS <= 200 &&
                   CFG_PID_I_LIMIT_PCT == 20,
               "Recheck the rational gains and bounds for this configuration");
_Static_assert((int64_t)I_ERROR_MAX *I_RP + I_DEN / 2 <= INT32_MAX, "I numerator overflow");

typedef struct
{
    q16_t value;
    int32_t remainder;
} Integral;

/* Preconditions: |error| <= I_ERROR_MAX and gain is I_RP or I_YAW. */
FORCE_INLINE Integral integral_next(Integral old, q16_t error, int32_t gain)
{
    int32_t num = error * gain + old.remainder;
    q16_t value = old.value + num / I_DEN;
    int32_t rem = num % I_DEN;
    /* Resolve ties on the final value so a zero input never moves it. */
    if (q16_abs(rem) > I_DEN / 2 || (q16_abs(rem) == I_DEN / 2 && value % 2))
    {
        int32_t sign = rem < 0 ? -1 : 1;
        value += sign;
        rem -= sign * I_DEN;
    }
    /* Discard only the fraction beyond a rail. Retain inward fractions. */
    if (value > PID_I_MAX_US_Q16 || (value == PID_I_MAX_US_Q16 && rem > 0))
        return (Integral){PID_I_MAX_US_Q16, 0};
    if (value < -PID_I_MAX_US_Q16 || (value == -PID_I_MAX_US_Q16 && rem < 0))
        return (Integral){-PID_I_MAX_US_Q16, 0};
    return (Integral){value, rem};
}
