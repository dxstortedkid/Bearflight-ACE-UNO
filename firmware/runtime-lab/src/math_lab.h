/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "math_kernels.h"
#include <string.h>

enum
{
    METRICS = 8
};
typedef struct
{
    uint32_t first, sum, peak;
} Timing;
typedef struct
{
    uint32_t signature, errors;
    Timing cost[METRICS];
} MathReport;
static MathReport results;

static inline uint32_t bits(float x)
{
    uint32_t word;
    _Static_assert(sizeof x == sizeof word, "Expected binary32 storage");
    memcpy(&word, &x, sizeof word);
    return word;
}

#if LAB_MATH == 5
#define SCALAR_WORD(x) bits(x)
#else
#define SCALAR_WORD(x) ((uint32_t)(x))
#endif
#if LAB_MATH >= 5
#define UNIT_WORD(x) bits(x)
#else
#define UNIT_WORD(x) SCALAR_WORD(x)
#endif

#ifdef MATH_HOST
#define MEASURE(index, expr) (expr)
#else
static inline void add_cost(unsigned index, unsigned i, uint32_t cost)
{
    Timing *t = &results.cost[index];
    if (!i)
        t->first = cost;
    if (cost > t->peak)
        t->peak = cost;
    if (UINT32_MAX - t->sum < cost)
        ++results.errors;
    t->sum += cost;
}
#define MEASURE(index, expr)                                                                       \
    do                                                                                             \
    {                                                                                              \
        uint32_t before = cycles();                                                                \
        expr;                                                                                      \
        add_cost(index, i, cycles() - before);                                                     \
    } while (0)
#endif

/* The emulator calls this entry directly with initialized sections and gp.
 * The board reports only after all measured intervals have closed. */
KERNEL void math_run(void)
{
    results = (MathReport){.signature = 1};
    MathState s = {.q = {to_unit(encode(16384))}}, combined = s;
    for (unsigned i = 0; i < MATH_SAMPLES; ++i)
    {
        Stimulus in = stimulus(i);
        Scalar mul, div = 0;
        bool ok;
        MEASURE(0, (void)0);
        MEASURE(1, mul = math_mul(in.accel[0], in.accel[1]));
        MEASURE(2, ok = math_div(in.accel[0], in.accel[1], &div));
        MEASURE(3, math_filter(&s, &in));
        MEASURE(4, ok &= math_vector(&s, &in));
        MEASURE(5, ok &= math_quat(&s, &in));
        MEASURE(6, math_pid(&s, &in));
        MEASURE(7, ok &= math_pipeline(&combined, &in));
        if (!ok || s.filtered != combined.filtered || s.integral != combined.integral ||
            s.command != combined.command || memcmp(s.q, combined.q, sizeof s.q) ||
            memcmp(s.vector, combined.vector, sizeof s.vector))
            ++results.errors;
        uint32_t words[] = {
            SCALAR_WORD(mul),       SCALAR_WORD(div),        SCALAR_WORD(s.filtered),
            UNIT_WORD(s.vector[0]), UNIT_WORD(s.vector[1]),  UNIT_WORD(s.vector[2]),
            UNIT_WORD(s.q[0]),      UNIT_WORD(s.q[1]),       UNIT_WORD(s.q[2]),
            UNIT_WORD(s.q[3]),      SCALAR_WORD(s.integral), SCALAR_WORD(s.command)};
        for (unsigned j = 0; j < sizeof words / sizeof words[0]; ++j)
            results.signature = results.signature * 33U + words[j];
#ifdef MATH_HOST
        trace(words, sizeof words);
#endif
    }
}

#ifndef MATH_HOST
static void math_report(void)
{
#if LAB_MATH_RAM
    field("MATH kind=", 7);
#else
    field("MATH kind=", LAB_MATH);
#endif
    field(" source=", elbear_clock_read().source);
    field(" samples=", MATH_SAMPLES);
    field(" signature=", results.signature);
    field(" errors=", results.errors);
    for (unsigned i = 0; i < METRICS; ++i)
    {
        field(" ", results.cost[i].first);
        field(" ", results.cost[i].sum);
        field(" ", results.cost[i].peak);
    }
    text("\r\n");
}
#endif
