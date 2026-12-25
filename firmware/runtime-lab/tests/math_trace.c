/* SPDX-License-Identifier: GPL-3.0-only */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#ifndef LAB_MATH
#define LAB_MATH 1
#define SELF_TEST
#endif
#define MATH_HOST
static void trace(const uint32_t *words, size_t size)
{
#ifdef SELF_TEST
    (void)words;
    (void)size;
#else
    assert(fwrite(words, size, 1, stdout) == 1);
#endif
}
#include "math_lab.h"

#ifndef SELF_TEST
static double decode_unit(Unit x)
{
#if LAB_MATH < 5
    return (double)x / SCALE;
#else
    return x;
#endif
}

static void check_drift(void)
{
    MathState s = {.q = {to_unit(encode(16384))}};
    Stimulus in = {.accel = {encode(1), encode(-1), 0}, .rate = {0, 0, encode(64)}, .us = 1000};
    bool valid = math_vector(&s, &in);
    assert(valid == (LAB_MATH != 1));
    for (unsigned i = 0; i < 100000; ++i)
        assert(math_quat(&s, &in));
    assert(s.q[1] == 0 && s.q[2] == 0);
    fprintf(stderr, "%.17g %.17g %.17g %.17g\n", decode_unit(s.vector[0]), decode_unit(s.vector[1]),
            decode_unit(s.q[0]), decode_unit(s.q[3]));
}
#endif

int main(void)
{
    Scalar one = encode(16384), neg = encode(-16384), out = one;
    assert(!math_div(one, 0, &out) && out == one);
    assert(math_div(neg, encode(-8192), &out) && out == one);
    assert(math_mul(neg, neg) == one);
    WideUnit zero[4] = {0};
    Unit dst[4] = {to_unit(one)};
    assert(!normalize(dst, zero, 4) && dst[0] == to_unit(one));
#if LAB_MATH < 5
    WideUnit excessive[] = {SCALE + SCALE / 8 + 1};
    assert(!normalize(dst, excessive, 1));
#if LAB_MATH == 4
    WideUnit overflow[] = {-SCALE, -SCALE, -SCALE, -SCALE};
    assert(!normalize(dst, overflow, 4));
#endif
    assert(rounded(3, 2) == 2 && rounded(-3, 2) == -2);
    assert(root(UINT64_MAX) == (UINT64_C(1) << 32));
    for (uint64_t i = 1; i <= 65536; ++i)
    {
        assert(root(i * i + i) == i);
        assert(root(i * i + i + 1) == i + 1);
    }
#endif
    MathState s = {0};
    Stimulus in = {.us = 1500};
    for (unsigned i = 0; i < 2048; ++i)
    {
        s.filtered = one;
        math_pid(&s, &in);
    }
    assert(s.integral == encode(4096));
    for (unsigned i = 0; i < 2048; ++i)
    {
        s.filtered = neg;
        math_pid(&s, &in);
    }
    assert(s.integral == encode(-4096));
    math_run();
    assert(!results.errors);
#ifdef SELF_TEST
    assert(results.signature == 1847276389U);
    puts("PASS: integer arithmetic boundaries and trace");
#else
    fprintf(stderr, "%u\n", results.signature);
    check_drift();
#endif
}
