/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "q16.h"
#include <stdbool.h>

/* Experimental 500 Hz IMU-only attitude, body to world, scalar first. */
typedef struct
{
    q16_t q[4], integral[3];
    int32_t remainder[4], bias_remainder[3];
} Mahony;

void mahony_reset(Mahony *m);
bool mahony_update(Mahony *m, const q16_t acc_g[3], const q16_t gyro_dps[3]);
