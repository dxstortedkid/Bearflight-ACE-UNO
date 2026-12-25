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
#endif
}
