/* SPDX-License-Identifier: GPL-3.0-only */
#include "../tools/yaw.h"
#include <assert.h>
#include <stdlib.h>

_Static_assert(LOOP_FREQ_HZ == 500, "These reference cases use 500 Hz");

typedef struct
{
    YawCarry fixed, nominal;
    int64_t rates, fixed_total, nominal_total;
} Trace;

/* Compare against one exact sum since the last reference reset, at every tick. */
static void check(YawCarry y, int64_t total, int64_t numerator, int32_t divisor)
{
    int64_t error = numerator - total * divisor;
    assert(error == y.remainder && 2 * llabs(error) <= divisor);
    if (2 * llabs(error) == divisor)
        assert(total % 2 == 0);
    assert(y.deg > -180 * 65536 && y.deg <= 180 * 65536);
    assert((total - y.deg) % (360 * 65536) == 0);
}

static void push(Trace *t, q16_t rate)
{
    t->rates += rate;
    t->fixed_total += yaw_fixed_dt(&t->fixed, rate);
    t->nominal_total += yaw_nominal_dt(&t->nominal, rate);
    check(t->fixed, t->fixed_total, t->rates * 131, 65536);
    check(t->nominal, t->nominal_total, t->rates, 500);
}

int main(void)
{
    for (int sign = -1; sign <= 1; sign += 2)
    {
        Trace t = {0};
        push(&t, sign * 250);
        assert(t.nominal.deg == 0);
        push(&t, sign * 500);
        assert(t.nominal.deg == sign * 2);
        for (unsigned i = 0; i < 1000; ++i)
            push(&t, 0);
        assert(t.fixed.remainder && t.nominal.remainder);
        yaw_reset(&t.fixed);
        yaw_reset(&t.nominal);
        t.rates = t.fixed_total = t.nominal_total = 0;
        push(&t, 0);

        /* Hit the exact wrap boundary, then reverse after multiple revolutions. */
        for (unsigned i = 0; i < 2500; ++i)
        {
            push(&t, sign * 360 * 65536);
            if (i == 249)
                assert(t.nominal.deg == 180 * 65536);
        }
        assert(t.nominal_total == sign * 1800 * 65536);
        for (unsigned i = 0; i < 2500; ++i)
            push(&t, -sign * 360 * 65536);
        assert(!t.nominal_total && !t.fixed_total);

        /* A rate of one Q16.16 code accumulates even below one angle code per tick. */
        for (unsigned i = 0; i < 300000; ++i)
            push(&t, sign);
        assert(t.nominal_total == sign * 600);
    }
    Trace t = {0};
    push(&t, INT32_MAX);
    push(&t, INT32_MIN);
    uint32_t state = 17;
    for (unsigned i = 0; i < 1000000; ++i)
    {
        state = state * 1664525u + 1013904223u;
        push(&t, (int32_t)(state >> 3) - (1 << 28));
    }
}
