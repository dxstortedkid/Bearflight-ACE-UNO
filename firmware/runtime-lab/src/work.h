/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Foreground experiment hooks. Timer, UART and trap handling stay in the fixture. */
static struct
{
    uint32_t iterations, state, peak_cycles, max_finish_us, late;
} work;

static void work_start(Trial trial)
{
    work.iterations = trial == BASELINE ? 0 : (trial == MEDIUM ? 512 : 1536);
    work.state = 1;
    work.peak_cycles = work.max_finish_us = work.late = 0;
}

static void work_step(uint32_t target)
{
    uint32_t start = cycles();
    uint32_t x = work.state;
    for (uint32_t i = 0; i < work.iterations; ++i)
        x = (x ^ (x >> 13)) * 1664525U + 1013904223U;
    work.state = x;
    uint32_t elapsed = cycles() - start;
    uint32_t finish = SCR1_TIMER->MTIME - target;
    if (elapsed > work.peak_cycles)
        work.peak_cycles = elapsed;
    if (finish > work.max_finish_us)
        work.max_finish_us = finish;
    if (finish >= PERIOD_US)
        ++work.late;
}

static void work_report(void)
{
    field("LOAD source=", elbear_clock_read().source);
    field(" iterations=", work.iterations);
    field(" state=", work.state);
    field(" work_cycles=", work.peak_cycles);
    field(" finish_us=", work.max_finish_us);
    field(" late=", work.late);
}
