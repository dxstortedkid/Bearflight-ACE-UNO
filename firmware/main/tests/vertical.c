/* SPDX-License-Identifier: GPL-3.0-only */
#include "vertical.h"
#include <assert.h>
#include <math.h>

static void check_projection(void)
{
    Vertical v = {0};
    for (int r = -60; r <= 60; r += 5)
        for (int p = -60; p <= 60; p += 5)
        {
            double roll = r * 0.017453292519943295;
            double pitch = p * 0.017453292519943295;
            q16_t a[] = {Q16_FROM_FLOAT(-sin(pitch)), Q16_FROM_FLOAT(sin(roll) * cos(pitch)),
                         Q16_FROM_FLOAT(cos(roll) * cos(pitch))};
            assert(vertical_predict(&v, a, Q16_FROM_INT(r), Q16_FROM_INT(p)));
            assert(q16_abs(v.accel_cms2) < Q16_FROM_FLOAT(0.25));
            assert(!v.valid);
        }
}

static void check_move(int sign)
{
    Vertical v = {0};
    double sensor = 0, baro = 0;
    const double pi = 3.141592653589793;
    /* A 40 cm half-cosine transfer in one second with simulated mode A lag. */
    for (int i = 0; i < 3500; ++i)
    {
        double t = (i - 500) / 500.0;
        double h = t < 0 ? 0 : t > 1 ? 40 : 20 - 20 * cos(pi * t);
        double a = t < 0 || t > 1 ? 0 : 20 * pi * pi * cos(pi * t);
        q16_t acc[] = {0, 0, Q16_FROM_FLOAT(1 + sign * a / 980.665)};
        assert(vertical_predict(&v, acc, 0, 0));
        if (i % 10 == 0)
        {
            sensor += (h - sensor) / 34;
            baro += (sensor - baro) / 16;
            vertical_correct(&v, sign * (int)round(baro));
        }
        assert(v.valid && fabs(v.height_cm / 65536.0 - sign * h) < 1);
        if (i == 1000)
            assert(baro < 15 && q16_abs(v.speed_cms) < Q16_ONE);
    }
}

int main(void)
{
    check_projection();
    check_move(1);
    check_move(-1);
    Vertical v = {0};
    q16_t a[] = {0, 0, Q16_FROM_FLOAT(1.005)};
    for (int i = 0; i < 30000; ++i)
    {
        assert(vertical_predict(&v, a, 0, 0));
        if (i % 10 == 0)
            vertical_correct(&v, 0);
    }
    assert(q16_abs(v.height_cm) < Q16_ONE && q16_abs(v.speed_cms) < Q16_ONE);
    assert(q16_abs(v.bias_cms2 - Q16_FROM_FLOAT(4.90)) < Q16_FROM_FLOAT(0.1));
    for (int i = 0; i < 126; ++i)
        vertical_predict(&v, a, 0, 0);
    assert(!v.valid && !v.speed_cms);
    vertical_correct(&v, 20);
    assert(v.valid && v.height_cm == Q16_FROM_INT(20));
    assert(!vertical_predict(&v, a, Q16_FROM_INT(61), 0) && !v.valid);
    a[2] = INT32_MIN;
    assert(!vertical_predict(&v, a, 0, 0));
    vertical_correct(&v, INT32_MAX);
    assert(!v.valid);
}
