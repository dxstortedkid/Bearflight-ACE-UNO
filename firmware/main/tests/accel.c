/* SPDX-License-Identifier: GPL-3.0-only */
#include "accel.h"
#include <assert.h>

static const int16_t gyro[3] = {10, -22, -1};
static const q16_t bias[3] = {39960, -87912, -3996};

/* Preserve the measured primary-axis sums; synthesize the individual samples. */
static int capture(AccelCapture *c, unsigned face)
{
    static const int sums[] = {660511, -653299, 657854, -657758, 700776, -620614};
    int total = sums[face];
    int16_t raw[3] = {0};
    accel_begin(c);
    for (int n = 160; n; --n)
    {
        raw[face / 2] = total / n;
        total -= raw[face / 2];
        int result = accel_sample(c, raw, gyro, bias);
        if (n == 1)
            return result;
        assert(result == ACC_WAIT);
    }
    return ACC_RETRY;
}

int main(void)
{
    AccelCapture c = {0};
    AccelProfile p = {{0}, {Q16_ONE, Q16_ONE, Q16_ONE}};
    int16_t raw[] = {0, 0, 4096};
    accel_begin(&c);
    assert(accel_sample(&c, raw, gyro, bias) == ACC_WAIT);
    raw[0] = 1000;
    assert(accel_sample(&c, raw, gyro, bias) == ACC_RETRY);
    accel_begin(&c);
    for (int i = 0; i < 160; ++i)
        assert(accel_sample(&c, raw, gyro, bias) == (i == 159 ? ACC_RETRY : ACC_WAIT));
    accel_begin(&c);
    assert(accel_sample(&c, raw, raw, bias) == ACC_RETRY && !c.mask);
    /* With +10.5 counts of bias, +60 is within the 50-count limit, -40 is outside. */
    const q16_t fractional[3] = {41958, -87912, -3996};
    int16_t turn[3] = {60, -22, -1};
    accel_begin(&c);
    assert(accel_sample(&c, raw, turn, fractional) == ACC_WAIT);
    turn[0] = -40;
    assert(accel_sample(&c, raw, turn, fractional) == ACC_RETRY);
    for (int face = 5; face >= 0; --face)
    {
        assert(!accel_fit(&c, &p) && p.offset[2] == 0);
        assert(capture(&c, face) == face);
        assert(capture(&c, face) == ACC_DUPLICATE);
    }
    assert(accel_fit(&c, &p));
    const AccelProfile expected = {{361, 5, 4008}, {65382, 65292, 65007}};
    for (int i = 0; i < 3; ++i)
    {
        assert(q16_abs(p.offset[i] - expected.offset[i]) <= 1);
        assert(q16_abs(p.gain[i] - expected.gain[i]) <= 2);
        assert(accel_correct(&p, i, INT16_MIN) < 0 && accel_correct(&p, i, INT16_MAX) > 0);
    }
    assert(q16_abs(accel_correct(&p, 2, 4380) - Q16_ONE) < 8);
    assert(q16_abs(accel_correct(&p, 2, -3879) + Q16_ONE) < 8);
    c.means[4] = 0;
    assert(!accel_fit(&c, &p) && p.offset[2] == 4008);
}
