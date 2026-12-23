/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "q16.h"

/* MPU ±2000 deg/s range, nominal sensitivity 16.4 counts per deg/s. */
#define GYRO_DPS_PER_COUNT_Q16 3996
#define GYRO_CAL_SAMPLES       256

/* Scale the full signed sum before rounding to the nearest Q16.16 deg/s.
 * The sum fits in 24 bits; the scaled intermediate needs 36 bits. */
FORCE_INLINE q16_t gyro_bias_dps(int32_t sum)
{
    int64_t scaled = (int64_t)sum * GYRO_DPS_PER_COUNT_Q16;
    int32_t half = GYRO_CAL_SAMPLES / 2;
    return (q16_t)((scaled + (scaled < 0 ? -half : half)) / GYRO_CAL_SAMPLES);
}

FORCE_INLINE q16_t gyro_rate_dps(int16_t raw, q16_t bias_dps)
{
    return raw * GYRO_DPS_PER_COUNT_Q16 - bias_dps;
}
