/* SPDX-License-Identifier: GPL-3.0-only */
#include "mahony.h"

void mahony_reset(Mahony *m)
{
    *m = (Mahony){.q = {Q16_ONE}};
}

/* Carry fractions of an LSB through integration at low rates. */
static int32_t increment(int32_t value, int32_t divisor, int32_t *carry)
{
    int32_t total = value + *carry;
    *carry = total % divisor;
    return total / divisor;
}

static q16_t square_norm(const q16_t *v, unsigned n)
{
    q16_t sum = 0;
    for (unsigned i = 0; i < n; ++i)
        sum += q16_mul(v[i], v[i]);
    return sum;
}

/* Newton iteration for 1/sqrt(s), used only near unit magnitude. */
static q16_t inverse_norm(q16_t s, unsigned steps)
{
    q16_t k = Q16_ONE;
    for (unsigned i = 0; i < steps; ++i)
        k = q16_mul(k, 3 * Q16_ONE - q16_mul(s, q16_mul(k, k))) / 2;
    return k;
}

bool mahony_update(Mahony *m, const q16_t acc_g[3], const q16_t gyro_dps[3])
{
    for (unsigned i = 0; i < 3; ++i)
    {
        if (acc_g[i] < -8 * Q16_ONE || acc_g[i] > 8 * Q16_ONE || gyro_dps[i] < -2000 * Q16_ONE ||
            gyro_dps[i] > 2000 * Q16_ONE)
        {
            mahony_reset(m);
            return false;
        }
    }
    q16_t w = m->q[0], x = m->q[1], y = m->q[2], z = m->q[3];
    q16_t error[3] = {0};
    q16_t s = square_norm(acc_g, 3);
    if (s >= Q16_FROM_FLOAT(0.85 * 0.85) && s <= Q16_FROM_FLOAT(1.15 * 1.15))
    {
        q16_t k = inverse_norm(s, 3);
        q16_t a = q16_mul(acc_g[0], k), b = q16_mul(acc_g[1], k), c = q16_mul(acc_g[2], k);
        q16_t gx = 2 * (q16_mul(x, z) - q16_mul(w, y));
        q16_t gy = 2 * (q16_mul(y, z) + q16_mul(w, x));
        q16_t gz = Q16_ONE - 2 * (q16_mul(x, x) + q16_mul(y, y));
        error[0] = q16_mul(b, gz) - q16_mul(c, gy);
        error[1] = q16_mul(c, gx) - q16_mul(a, gz);
        error[2] = q16_mul(a, gy) - q16_mul(b, gx);
    }
    q16_t rate[3];
    for (unsigned i = 0; i < 3; ++i)
    {
        /* Kp = 2/s, Ki = 0.05/s². Limit bias feedback to 0.1 rad/s. */
        int32_t di = increment(error[i], 10000, &m->bias_remainder[i]);
        m->integral[i] = q16_clamp(m->integral[i] + di, -6554, 6554);
        rate[i] = (int64_t)gyro_dps[i] * 3141593 / 180000000 + 2 * error[i] + m->integral[i];
    }
    q16_t p = rate[0], q = rate[1], r = rate[2];
    q16_t dq[4] = {
        -q16_mul(x, p) - q16_mul(y, q) - q16_mul(z, r),
        q16_mul(w, p) + q16_mul(y, r) - q16_mul(z, q),
        q16_mul(w, q) + q16_mul(z, p) - q16_mul(x, r),
        q16_mul(w, r) + q16_mul(x, q) - q16_mul(y, p),
    };
    for (unsigned i = 0; i < 4; ++i)
        m->q[i] += increment(dq[i], 1000, &m->remainder[i]);
    /* One Newton normalization step. Carry the correction at the same
     * precision as dq; rounding each component down biases slow rotations. */
    int64_t error_q32 = (int64_t)Q16_ONE * Q16_ONE;
    for (unsigned i = 0; i < 4; ++i)
        error_q32 -= (int64_t)m->q[i] * m->q[i];
    for (unsigned i = 0; i < 4; ++i)
    {
        int32_t correction = (error_q32 * m->q[i] * 500) / (1LL << 32);
        m->q[i] += increment(correction, 1000, &m->remainder[i]);
    }
    return true;
}
