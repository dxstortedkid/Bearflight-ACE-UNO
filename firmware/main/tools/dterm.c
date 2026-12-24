/* SPDX-License-Identifier: GPL-3.0-only */
/* Host replay only. No board, receiver or ESC driver is linked. */
#include "ctrl.h"
#include "gy91/sensors.h"
#include "gyro.h"
#include "integral.h"
#include <stdio.h>

_Static_assert(LOOP_FREQ_HZ == 500 && MIX_DESAT_ENABLED, "Expected 500 Hz Quad-X desaturation");

/* In this Quad-X matrix each pair of channels differs by twice a sum or
 * difference of two axes. A common shift cannot recover an excessive span. */
static bool clips(q16_t r, q16_t p, q16_t y)
{
    r = q16_abs(r);
    p = q16_abs(p);
    y = q16_abs(y);
    const q16_t half = Q16_FROM_INT(ESC_US_MAX_LIMIT - ESC_US_IDLE) / 2;
    return r + p > half || r + y > half || p + y > half;
}

enum
{
    PI,
    PID,
    BYPASS,
    MODES
};

static int sample(Ctrl_t *c, const GY91_t *imu, Integral carry[2])
{
    uint16_t motor[4], pi_motor[4];
    q16_t previous[] = {c->roll.prev_gyro, c->pitch.prev_gyro};
    ctrl_step_500hz(c, true, true, 1500, 0, 0, 0, 0, 0, imu->gyr_dps, motor);
    int32_t row[17] = {gyro_rate_dps(imu->raw_gyr[0], imu->gyro_bias_dps[0]), imu->gyr_dps[0]};
    row[12] = imu->gyr_dps[1];
    if (c->thr_filt_us <= ESC_US_IDLE + 20U)
        return fwrite(row, sizeof(row), 1, stdout) != 1;

    /* Reconstruct the axis sums before limiting. P, I and the input history
     * are identical in all three cases because there is no plant feedback. */
    const PID_Axis_t *axis[] = {&c->roll, &c->pitch};
    q16_t u[MODES][2];
    for (unsigned i = 0; i < 2; ++i)
    {
        q16_t rate = imu->gyr_dps[i];
        carry[i] = integral_next(carry[i], -rate, I_RP);
        row[15 + i] = carry[i].value;
        q16_t pi = q16_mul(PID_RP_KP_Q16, -rate) + axis[i]->integ;
        row[2 + i] = -q16_mul(PID_RP_KD_RATE_Q16, axis[i]->d_filt);
        row[4 + i] = -q16_mul(PID_RP_KD_RATE_Q16, rate - previous[i]);
        u[PI][i] = pi;
        u[PID][i] = pi + row[2 + i];
        u[BYPASS][i] = pi + row[4 + i];
    }
    for (unsigned m = 0; m < MODES; ++m)
    {
        for (unsigned i = 0; i < 2; ++i)
        {
            q16_t v = q16_clamp(u[m][i], -PID_OUT_MAX_US_Q16, PID_OUT_MAX_US_Q16);
            if (v != u[m][i])
                row[8] |= 1 << m;
            u[m][i] = v;
        }
        if (clips(u[m][0], u[m][1], c->u_yaw))
            row[9] |= 1 << m;
    }
    if (u[PID][0] != c->u_roll || u[PID][1] != c->u_pitch || PID_YAW_KD_RATE_Q16 != 0)
        return 1;
    row[10] = c->u_roll;
    row[11] = c->u_pitch;
    row[13] = c->roll.integ;
    row[14] = c->pitch.integ;
    ctrl_mix_quadx(true, c->thr_filt_us, u[PI][0], u[PI][1], c->u_yaw, pi_motor);
    for (unsigned i = 0; i < 4; ++i)
    {
        int delta = (int)motor[i] - pi_motor[i];
        row[6] += delta * delta;
        if (q16_abs(delta) > row[7])
            row[7] = q16_abs(delta);
    }
    return fwrite(row, sizeof(row), 1, stdout) != 1;
}

int main(void)
{
    GY91_t imu = {.accel = {{361, 5, 4008}, {65382, 65292, 65007}}};
    Ctrl_t ctrl;
    Integral carry[2] = {0};
    ctrl_reset(&ctrl);
    if (fread(imu.gyro_bias_dps, sizeof(q16_t), 3, stdin) != 3)
        return 1;
    uint8_t rx[15] = {0};
    size_t bytes;
    unsigned n = 0;
    while ((bytes = fread(rx + 1, 1, 14, stdin)))
    {
        if (bytes != 14 || !mpu_update(&imu, rx) || sample(&ctrl, &imu, carry))
            return 1;
        ++n;
    }
    return !n || ferror(stdin) || fflush(stdout) != 0;
}
