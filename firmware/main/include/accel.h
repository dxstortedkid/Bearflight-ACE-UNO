/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "q16.h"
#include <stdbool.h>

/* Board axes after mounting rotation. Offset in g and dimensionless gain. */
typedef struct
{
    q16_t offset[3], gain[3];
} AccelProfile;

FORCE_INLINE q16_t accel_correct(const AccelProfile *p, unsigned axis, int16_t raw)
{
    return q16_mul(raw * 16 - p->offset[axis], p->gain[axis]);
}

typedef struct
{
    int32_t means[6], sum[3];
    int16_t low[3], high[3];
    unsigned remaining, mask;
} AccelCapture;

enum
{
    ACC_WAIT = -1,
    ACC_RETRY = -2,
    ACC_DUPLICATE = -3
};
void accel_begin(AccelCapture *c);
int accel_sample(AccelCapture *c, const int16_t raw[3], const int16_t gyro[3],
                 const q16_t bias_dps[3]);
bool accel_fit(const AccelCapture *c, AccelProfile *out);
