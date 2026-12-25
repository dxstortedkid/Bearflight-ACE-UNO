/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "numeric.h"

/* Keep the same call boundaries on host and RV32. */
#if defined(__clang__)
#define KERNEL static __attribute__((noinline))
#else
#define KERNEL static __attribute__((noipa))
#endif

enum
{
    MATH_SAMPLES = 2048
};
typedef struct
{
    Scalar accel[3], rate[3];
    uint32_t us;
} Stimulus;
typedef struct
{
    Scalar filtered, integral, previous, command;
    Unit vector[3], q[4];
} MathState;

static inline Stimulus stimulus(unsigned i)
{
    int32_t phase = (int32_t)(i % 256);
    int32_t x = (phase < 128 ? phase : 256 - phase) * 128 - 8192;
    bool slow = i < MATH_SAMPLES / 2;
    Stimulus s = {
        .accel = {encode(x), encode(10240 + x / 8), encode(4096)},
        .rate = {encode(slow ? 0 : x), encode(slow ? 0 : 4096), encode(slow ? 64 : -6144)},
        .us = i % 4 == 0 ? 500 : (i % 4 == 2 ? 1500 : 1000)};
    return s;
}

#if !LAB_BUDGET
KERNEL Scalar math_mul(Scalar a, Scalar b)
{
#if LAB_MATH == 5
    return bounded(a * b);
#else
    return bounded(rounded((int64_t)a * b, SCALE));
#endif
}

KERNEL bool math_div(Scalar a, Scalar b, Scalar *out)
{
    if (!b)
        return false;
#if LAB_MATH == 5
    *out = bounded(a / b);
#else
    int64_t d = b;
    *out = bounded(rounded((int64_t)a * (d < 0 ? -SCALE : SCALE), d < 0 ? -d : d));
#endif
    return true;
}
#endif

MATH_HOT KERNEL void math_filter(MathState *s, const Stimulus *in)
{
#if LAB_MATH == 5
    s->filtered += (in->accel[0] - s->filtered) * 0.125f;
#else
    s->filtered = bounded(s->filtered + rounded((int64_t)in->accel[0] - s->filtered, 8));
#endif
}

MATH_HOT KERNEL bool math_vector(MathState *s, const Stimulus *in)
{
    WideUnit v[3];
    for (unsigned i = 0; i < 3; ++i)
        v[i] = to_unit(in->accel[i]);
    return normalize(s->vector, v, 3);
}

static inline WideUnit product(Unit a, Unit b)
{
#if LAB_MATH >= 5
    return a * b;
#else
    return rounded((int64_t)a * b, SCALE);
#endif
}

MATH_HOT KERNEL bool math_quat(MathState *s, const Stimulus *in)
{
    /* First-order q + q*(0, omega*dt/2), scalar first, followed by normalization. */
    Unit delta[3];
    for (unsigned i = 0; i < 3; ++i)
    {
#if LAB_MATH >= 5
        delta[i] = to_unit(in->rate[i]) * ((float)in->us / 2000000.0f);
#else
        delta[i] = bounded(rounded((int64_t)in->rate[i] * in->us, 2000000));
#endif
    }
    Unit *q = s->q;
    Unit a = delta[0], b = delta[1], c = delta[2];
    WideUnit v[] = {
        q[0] - product(q[1], a) - product(q[2], b) - product(q[3], c),
        q[1] + product(q[0], a) + product(q[2], c) - product(q[3], b),
        q[2] + product(q[0], b) + product(q[3], a) - product(q[1], c),
        q[3] + product(q[0], c) + product(q[1], b) - product(q[2], a),
    };
    return normalize(q, v, 4);
}

MATH_HOT KERNEL void math_pid(MathState *s, const Stimulus *in)
{
    /* Synthetic one-axis arithmetic. No flight gains or actuator mapping. */
    Scalar e = s->filtered;
#if LAB_MATH == 5
    float dt = (float)in->us;
    float sum = s->integral + e * dt / 1000000.0f;
    s->integral = sum > 0.25f ? 0.25f : (sum < -0.25f ? -0.25f : sum);
    s->command = bounded(e * 0.5f + s->integral + (e - s->previous) * 125.0f / dt);
#else
    int64_t sum = s->integral + rounded((int64_t)e * in->us, 1000000);
    int64_t limit = SCALE / 4;
    s->integral = (Scalar)(sum > limit ? limit : (sum < -limit ? -limit : sum));
    int64_t d = rounded(((int64_t)e - s->previous) * 125, in->us);
    s->command = bounded(rounded(e, 2) + s->integral + d);
#endif
    s->previous = e;
}

MATH_HOT KERNEL bool math_pipeline(MathState *s, const Stimulus *in)
{
    math_filter(s, in);
    if (!math_vector(s, in) || !math_quat(s, in))
        return false;
    math_pid(s, in);
    return true;
}
