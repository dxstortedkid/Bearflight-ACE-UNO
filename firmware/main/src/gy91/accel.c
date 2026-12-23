/* SPDX-License-Identifier: GPL-3.0-only */
#include "accel.h"
#include "gyro.h"

enum
{
    SAMPLES = 160
};

void accel_begin(AccelCapture *c)
{
    c->remaining = SAMPLES;
    for (unsigned i = 0; i < 3; ++i)
    {
        c->sum[i] = 0;
        c->low[i] = INT16_MAX;
        c->high[i] = INT16_MIN;
    }
}

/* Return the accepted face (+X,-X,+Y,-Y,+Z,-Z), or a negative status. */
int accel_sample(AccelCapture *c, const int16_t raw[3], const int16_t gyro[3],
                 const q16_t bias_dps[3])
{
    if (!c->remaining)
        return ACC_WAIT;
    for (unsigned i = 0; i < 3; ++i)
    {
        if (raw[i] < c->low[i])
            c->low[i] = raw[i];
        if (raw[i] > c->high[i])
            c->high[i] = raw[i];
        if (c->high[i] - c->low[i] > 128 ||
            q16_abs(gyro_rate_dps(gyro[i], bias_dps[i])) > 50 * GYRO_DPS_PER_COUNT_Q16)
        {
            c->remaining = 0;
            return ACC_RETRY;
        }
        c->sum[i] += raw[i];
    }
    if (--c->remaining)
        return ACC_WAIT;

    int face = -1;
    for (unsigned i = 0; i < 3; ++i)
    {
        int32_t magnitude = q16_abs(c->sum[i]);
        if (magnitude <= 550 * SAMPLES)
            continue;
        if (face >= 0 || magnitude < 3400 * SAMPLES || magnitude > 4800 * SAMPLES)
            return ACC_RETRY;
        face = 2 * i + (c->sum[i] < 0);
    }
    if (face < 0)
        return ACC_RETRY;
    if (c->mask & (1U << face))
        return ACC_DUPLICATE;
    c->means[face] = c->sum[face / 2] * 16 / SAMPLES;
    c->mask |= 1U << face;
    return face;
}

bool accel_fit(const AccelCapture *c, AccelProfile *out)
{
    if (c->mask != 0x3f || c->remaining)
        return false;
    AccelProfile candidate;
    for (unsigned i = 0; i < 3; ++i)
    {
        int32_t pos = c->means[2 * i], neg = c->means[2 * i + 1];
        int32_t span = (pos - neg) / 2;
        candidate.offset[i] = (pos + neg) / 2;
        if (q16_abs(candidate.offset[i]) > 512 * 16 || span < 3700 * 16 || span > 4500 * 16)
            return false;
        candidate.gain[i] = ((1LL << 32) + span / 2) / span;
    }
    *out = candidate;
    return true;
}
