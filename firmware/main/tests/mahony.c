/* SPDX-License-Identifier: GPL-3.0-only */
#include "mahony.h"
#include <assert.h>
#include <math.h>

static double angle(q16_t component, q16_t w)
{
    return atan2(component, w) * 360 / 3.141592653589793;
}

int main(void)
{
    Mahony m;
    q16_t up[3] = {0, 0, Q16_ONE}, zero[3] = {0};
    mahony_reset(&m);
    for (unsigned i = 0; i < 5000; ++i)
        assert(mahony_update(&m, up, zero));
    assert(m.q[0] == Q16_ONE && !m.q[1] && !m.q[2] && !m.q[3]);
    for (int sign = -1; sign <= 1; sign += 2)
    {
        mahony_reset(&m);
        q16_t spin[3] = {0, 0, sign * 90 * Q16_ONE};
        for (unsigned i = 0; i < 500; ++i)
            assert(mahony_update(&m, up, spin));
        assert(fabs(angle(m.q[3], m.q[0]) - sign * 90) < 0.1);
        mahony_reset(&m);
        q16_t tilt[3] = {0, sign * 32768, 56756};
        for (unsigned i = 0; i < 2500; ++i)
            assert(mahony_update(&m, tilt, zero));
        assert(fabs(angle(m.q[1], m.q[0]) - sign * 30) < 0.5);
        mahony_reset(&m);
        q16_t slow[3] = {0, 0, sign * 6554};
        for (unsigned i = 0; i < 5000; ++i)
            assert(mahony_update(&m, zero, slow));
        assert(fabs(angle(m.q[3], m.q[0]) - sign) < 0.03);
    }
    mahony_reset(&m);
    q16_t burst[3] = {2 * Q16_ONE, 0, Q16_ONE};
    assert(mahony_update(&m, burst, zero) && !m.q[2]);
    q16_t bias[3] = {0, Q16_ONE, 0};
    for (unsigned i = 0; i < 90000; ++i)
        assert(mahony_update(&m, up, bias));
    assert(fabs(angle(m.q[2], m.q[0])) < 0.05);
    bias[0] = INT32_MIN;
    assert(!mahony_update(&m, up, bias) && m.q[0] == Q16_ONE && !m.integral[1]);
}
