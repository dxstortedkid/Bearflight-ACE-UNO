/* SPDX-License-Identifier: GPL-3.0-only */
#include "deadline.h"
#include <assert.h>
#include <stdio.h>

static void trial(uint32_t hz, unsigned mode)
{
    const uint32_t period = 1000000U / hz;
    const uint64_t start = (UINT64_C(1) << 32) - 1000000U;
    LabDeadline d = {.next_us = start + period};
    uint32_t seen = 0, interrupts = 0, dispatches = 0;
    for (uint32_t i = 1; i <= 2 * hz; ++i)
    {
        /* Stall after release hz-1 for 3.5 periods. Release hz is the low-word wrap. */
        int stalled = mode && i >= hz && i < hz + 3;
        if (!stalled || mode == 1)
        {
            uint64_t now = start + (uint64_t)i * period;
            assert(lab_release(&d, now - 1, period) == 0);
            assert(lab_release(&d, now, period) == 1);
            assert(lab_release(&d, now, period) == 0);
            ++interrupts;
        }
        if (stalled && i < hz + 2)
            continue;
        if (stalled && mode == 2)
        {
            assert(lab_release(&d, start + i * period + period / 2, period) == 3);
            ++interrupts;
        }
        assert(lab_consume(&seen, d.elapsed) == (stalled ? 3U : 1U));
        assert(lab_consume(&seen, d.elapsed) == 0);
        assert(seen == i);
        ++dispatches;
    }
    assert(d.next_us == start + 2000000U + period);
    assert(d.elapsed - interrupts == (mode == 2 ? 2U : 0U));
    assert(interrupts - dispatches == (mode == 1 ? 2U : 0U));
}

int main(void)
{
    for (uint32_t hz = 500; hz <= 1000; hz *= 2)
    {
        for (unsigned mode = 0; mode <= 2; ++mode)
            trial(hz, mode);
        /* Reference schedule advances one deadline at a time, independently of division. */
        uint32_t period = 1000000U / hz;
        uint64_t now = UINT32_MAX - 10000U;
        uint64_t next = now + period;
        LabDeadline d = {.next_us = next};
        uint32_t seed = 1, count = 0;
        for (unsigned i = 0; i < 100000; ++i)
        {
            seed = seed * 1664525U + 1013904223U;
            now += seed % 20000U;
            uint32_t due = 0;
            while (next <= now)
            {
                next += period;
                ++due;
            }
            count += due;
            assert(lab_release(&d, now, period) == due);
            assert(d.next_us == next && d.elapsed == count);
        }
    }
    uint32_t seen = UINT32_MAX - 1U;
    assert(lab_consume(&seen, 1) == 3U);
    puts("PASS: six windows, 200000 schedule comparisons and publication wrap");
}
