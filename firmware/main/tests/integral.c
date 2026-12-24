/* SPDX-License-Identifier: GPL-3.0-only */
#include "../tools/integral.h"
#include <assert.h>

/* Compare the complete state to a wide, clamped sum after each update. */
static void check(Integral *i, int64_t *total, int32_t error, int32_t gain)
{
    const int64_t rail = (int64_t)PID_I_MAX_US_Q16 * I_DEN;
    *total += (int64_t)error * gain;
    if (*total > rail)
        *total = rail;
    if (*total < -rail)
        *total = -rail;
    *i = integral_next(*i, error, gain);
    assert((int64_t)i->value * I_DEN + i->remainder == *total);
    assert(q16_abs(i->remainder) <= I_DEN / 2);
    if (q16_abs(i->remainder) == I_DEN / 2)
        assert(i->value % 2 == 0);
    assert(q16_abs(i->value) <= PID_I_MAX_US_Q16);
}

int main(void)
{
    for (int gain = I_YAW; gain <= I_RP; gain += 2)
    {
        Integral i = {0};
        int64_t total = 0;
        for (int sign = -1; sign <= 1; sign += 2)
        {
            for (int k = 0; k < 10000; ++k)
            {
                check(&i, &total, sign, gain);
                check(&i, &total, 0, gain);
            }
            for (int k = 0; k < 300; ++k)
                check(&i, &total, sign * I_ERROR_MAX, gain);
            assert(i.value == sign * PID_I_MAX_US_Q16 && !i.remainder);
            check(&i, &total, -sign, gain);
            assert(i.remainder == -sign * gain);
            check(&i, &total, -sign * I_ERROR_MAX, gain);
            assert(q16_abs(i.value) < PID_I_MAX_US_Q16);
            i = (Integral){0};
            total = 0;
        }
        uint32_t seed = 42;
        for (int k = 0; k < 500000; ++k)
        {
            seed = seed * 1664525U + 1013904223U;
            int32_t e = (int32_t)(seed % (2 * I_ERROR_MAX + 1)) - I_ERROR_MAX;
            check(&i, &total, e, gain);
        }
    }
}
