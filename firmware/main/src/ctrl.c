/* SPDX-License-Identifier: GPL-3.0-only */
#include "ctrl.h"

RAM_FUNC void ctrl_reset(Ctrl_t *c)
{
    *c = (Ctrl_t){.thr_filt_us = ESC_US_IDLE};
}

/* Preserve the derivative reference even when control is inactive. */
static RAM_FUNC void inactive(Ctrl_t *c, const q16_t gyro[3], uint16_t throttle, uint16_t out[4])
{
    ctrl_reset(c);
    c->roll.prev_gyro = gyro[0];
    c->pitch.prev_gyro = gyro[1];
    c->yaw.prev_gyro = gyro[2];
    if (throttle != ESC_US_STOP)
        c->thr_filt_us = throttle;
    for (unsigned i = 0; i < ESC_MOTORS; ++i)
        out[i] = throttle;
}

static RAM_FUNC q16_t rate_pid(PID_Axis_t *axis, q16_t target, q16_t gyro, q16_t kp, q16_t ki,
                               q16_t kd_rate)
{
    q16_t error = target - gyro;
    q16_t p = q16_mul(kp, error);
    q16_t di = q16_mul(q16_mul(ki, error), LOOP_DT_Q16);
    axis->integ = q16_clamp(axis->integ + di, -PID_I_MAX_US_Q16, PID_I_MAX_US_Q16);

    q16_t delta = gyro - axis->prev_gyro;
    axis->prev_gyro = gyro;
    axis->d_filt += q16_mul(PID_D_LPF_ALPHA_Q16, delta - axis->d_filt);
    q16_t d = -q16_mul(kd_rate, axis->d_filt);
    return q16_clamp(p + axis->integ + d, -PID_OUT_MAX_US_Q16, PID_OUT_MAX_US_Q16);
}

static uint16_t throttle_step(uint16_t previous, uint16_t request)
{
    if (request < ESC_US_IDLE)
        request = ESC_US_IDLE;
    if (request > ESC_US_MAX_PILOT)
        request = ESC_US_MAX_PILOT;
#if CFG_ESC_SLEW_ENABLE
    if (request > previous + ESC_SLEW_US_PER_TICK)
        return previous + ESC_SLEW_US_PER_TICK;
    if (request + 2U * ESC_SLEW_US_PER_TICK < previous)
        return previous - 2U * ESC_SLEW_US_PER_TICK;
#else
    (void)previous;
#endif
    return request;
}

static q16_t target_rate(bool acro, q16_t setpoint, q16_t angle)
{
    q16_t rate = acro ? setpoint : q16_mul(PID_ANGLE_KP_Q16, setpoint - angle);
    return q16_clamp(rate, -PID_MAX_RATE_DPS_Q16, PID_MAX_RATE_DPS_Q16);
}

RAM_FUNC void ctrl_step_500hz(Ctrl_t *c, bool armed, bool acro_mode, uint16_t thr_us, q16_t roll_sp,
                              q16_t pitch_sp, q16_t yaw_sp_dps, q16_t roll_deg, q16_t pitch_deg,
                              const q16_t gyr_dps[3], uint16_t motors[ESC_MOTORS])
{
    if (!armed)
    {
        inactive(c, gyr_dps, ESC_US_STOP, motors);
        return;
    }
    c->thr_filt_us = throttle_step(c->thr_filt_us, thr_us);
    if (c->thr_filt_us <= ESC_US_IDLE + 20U)
    {
        inactive(c, gyr_dps, c->thr_filt_us, motors);
        return;
    }
    q16_t roll = target_rate(acro_mode, roll_sp, roll_deg);
    q16_t pitch = target_rate(acro_mode, pitch_sp, pitch_deg);
    q16_t yaw = q16_clamp(yaw_sp_dps, -PID_MAX_YAW_DPS_Q16, PID_MAX_YAW_DPS_Q16);
    c->u_roll =
        rate_pid(&c->roll, roll, gyr_dps[0], PID_RP_KP_Q16, PID_RP_KI_Q16, PID_RP_KD_RATE_Q16);
    c->u_pitch =
        rate_pid(&c->pitch, pitch, gyr_dps[1], PID_RP_KP_Q16, PID_RP_KI_Q16, PID_RP_KD_RATE_Q16);
    c->u_yaw =
        rate_pid(&c->yaw, yaw, gyr_dps[2], PID_YAW_KP_Q16, PID_YAW_KI_Q16, PID_YAW_KD_RATE_Q16);
    ctrl_mix_quadx(true, c->thr_filt_us, c->u_roll, c->u_pitch, c->u_yaw, motors);
}
