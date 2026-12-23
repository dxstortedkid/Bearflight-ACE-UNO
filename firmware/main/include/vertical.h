/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "q16.h"
#include <stdbool.h>

/* Relative to the barometer reference, positive up. All physical values Q16.16. */
typedef struct
{
    q16_t height_cm, speed_cms, accel_cms2, bias_cms2;
    q16_t sensor_cm, filtered_cm;
    unsigned age_ticks;
    bool valid;
} Vertical;

/* Call after each 500 Hz IMU update. Reset the state on missing IMU data. */
RAM_FUNC bool vertical_predict(Vertical *v, const q16_t acc_g[3], q16_t roll_deg, q16_t pitch_deg);
/* Call after successful mode A barometer updates at 50 Hz. */
RAM_FUNC void vertical_correct(Vertical *v, int32_t baro_cm);

/* Positive divisors for the correction terms applied at 50 Hz. */
typedef struct
{
    int32_t height_div, speed_div, bias_div;
    bool compensate_lag;
} VerticalTuning;

RAM_FUNC void vertical_correct_with(Vertical *v, int32_t baro_cm, const VerticalTuning *tuning);
