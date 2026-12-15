/**
 * @file ctrl.c
 * @brief Реализация каскадного ПИД (ANGLE/ACRO) и микшера Quad-X с десатурацией в SRAM.
 */
#include "ctrl.h"

RAM_FUNC void ctrl_reset(Ctrl_t *c) {
    c->roll.integ  = c->roll.d_filt  = c->roll.prev_gyro  = 0;
    c->pitch.integ = c->pitch.d_filt = c->pitch.prev_gyro = 0;
    c->yaw.integ   = c->yaw.d_filt   = c->yaw.prev_gyro   = 0;
    c->u_roll = c->u_pitch = c->u_yaw = 0;
    c->thr_filt_us = ESC_US_IDLE;
}

RAM_FUNC static q16_t pid_rate_step(PID_Axis_t *ax, q16_t sp_dps, q16_t gyro_dps,
                                    q16_t kp, q16_t ki, q16_t kd_rate) {
    q16_t err = sp_dps - gyro_dps;
    q16_t p   = q16_mul(kp, err);

    q16_t di  = q16_mul(q16_mul(ki, err), LOOP_DT_Q16);
    ax->integ = q16_clamp(ax->integ + di, -PID_I_MAX_US_Q16, PID_I_MAX_US_Q16);

    q16_t dg      = gyro_dps - ax->prev_gyro;
    ax->prev_gyro = gyro_dps;
    ax->d_filt   += q16_mul(PID_D_LPF_ALPHA_Q16, dg - ax->d_filt);
    q16_t d       = -q16_mul(kd_rate, ax->d_filt);

    return q16_clamp(p + ax->integ + d, -PID_OUT_MAX_US_Q16, PID_OUT_MAX_US_Q16);
}

RAM_FUNC void ctrl_mix_quadx(bool armed, uint16_t thr_us,
                             q16_t u_roll, q16_t u_pitch, q16_t u_yaw,
                             uint16_t motors_out[ESC_MOTORS]) {
    if (!armed) {
        motors_out[0] = motors_out[1] = motors_out[2] = motors_out[3] = ESC_US_STOP;
        return;
    }

    if (thr_us < ESC_US_IDLE)      thr_us = ESC_US_IDLE;
    if (thr_us > ESC_US_MAX_PILOT) thr_us = ESC_US_MAX_PILOT;
    q16_t t = Q16_FROM_INT(thr_us);

    q16_t mq[ESC_MOTORS] = {
        t + MIX_M1_P * u_pitch + MIX_M1_R * u_roll + MIX_M1_Y * u_yaw,
        t + MIX_M2_P * u_pitch + MIX_M2_R * u_roll + MIX_M2_Y * u_yaw,
        t + MIX_M3_P * u_pitch + MIX_M3_R * u_roll + MIX_M3_Y * u_yaw,
        t + MIX_M4_P * u_pitch + MIX_M4_R * u_roll + MIX_M4_Y * u_yaw
    };

#if MIX_DESAT_ENABLED
    q16_t lo_q = Q16_FROM_INT(ESC_US_IDLE);
    q16_t hi_q = Q16_FROM_INT(ESC_US_MAX_LIMIT);
    q16_t mmin = mq[0], mmax = mq[0];
    for (uint32_t ch = 1U; ch < ESC_MOTORS; ch++) {
        if (mq[ch] < mmin) mmin = mq[ch];
        if (mq[ch] > mmax) mmax = mq[ch];
    }

    q16_t shift = 0;
    if (mmax > hi_q) {
        shift = hi_q - mmax;
        if ((mmin + shift) < lo_q) shift = ((lo_q + hi_q) >> 1) - ((mmin + mmax) >> 1);
    } else if (mmin < lo_q) {
        shift = lo_q - mmin;
        if ((mmax + shift) > hi_q) shift = ((lo_q + hi_q) >> 1) - ((mmin + mmax) >> 1);
    }
    if (shift != 0) {
        for (uint32_t ch = 0U; ch < ESC_MOTORS; ch++) mq[ch] += shift;
    }
#endif

    for (uint32_t ch = 0U; ch < ESC_MOTORS; ch++) {
        int32_t u = Q16_TO_INT(mq[ch]);
        if (u < (int32_t)ESC_US_IDLE)      u = (int32_t)ESC_US_IDLE;
        if (u > (int32_t)ESC_US_MAX_LIMIT) u = (int32_t)ESC_US_MAX_LIMIT;
        motors_out[ch] = (uint16_t)u;
    }
}

RAM_FUNC void ctrl_step_500hz(Ctrl_t *c, bool armed, bool acro_mode, uint16_t thr_us,
                              q16_t roll_sp, q16_t pitch_sp, q16_t yaw_sp_dps,
                              q16_t roll_deg, q16_t pitch_deg, const q16_t gyr_dps[3],
                              uint16_t motors_out[ESC_MOTORS]) {
    if (!armed) {
        ctrl_reset(c);
        c->roll.prev_gyro  = gyr_dps[0];
        c->pitch.prev_gyro = gyr_dps[1];
        c->yaw.prev_gyro   = gyr_dps[2];
        motors_out[0] = motors_out[1] = motors_out[2] = motors_out[3] = ESC_US_STOP;
        return;
    }

    /* Ограничитель рывка (Slew-Rate) только на базовый газ пилота (ПИД без запаздывания) */
    if (thr_us < ESC_US_IDLE)      thr_us = ESC_US_IDLE;
    if (thr_us > ESC_US_MAX_PILOT) thr_us = ESC_US_MAX_PILOT;
#if CFG_ESC_SLEW_ENABLE
    if      (thr_us > c->thr_filt_us + ESC_SLEW_US_PER_TICK)        c->thr_filt_us = (uint16_t)(c->thr_filt_us + ESC_SLEW_US_PER_TICK);
    else if (c->thr_filt_us > thr_us + (ESC_SLEW_US_PER_TICK * 2U)) c->thr_filt_us = (uint16_t)(c->thr_filt_us - (ESC_SLEW_US_PER_TICK * 2U));
    else                                                            c->thr_filt_us = thr_us;
#else
    c->thr_filt_us = thr_us;
#endif

    /* На холостом ходу (газ <= Idle + 20 мкс): ровный Idle без подскока на земле */
    if (c->thr_filt_us <= (ESC_US_IDLE + 20U)) {
        c->roll.integ = c->pitch.integ = c->yaw.integ = 0;
        c->roll.d_filt = c->pitch.d_filt = c->yaw.d_filt = 0;
        c->roll.prev_gyro  = gyr_dps[0];
        c->pitch.prev_gyro = gyr_dps[1];
        c->yaw.prev_gyro   = gyr_dps[2];
        c->u_roll = c->u_pitch = c->u_yaw = 0;
        motors_out[0] = motors_out[1] = motors_out[2] = motors_out[3] = c->thr_filt_us;
        return;
    }

    q16_t r_sp, p_sp;
    if (acro_mode) {
        r_sp = q16_clamp(roll_sp,  -PID_MAX_RATE_DPS_Q16, PID_MAX_RATE_DPS_Q16);
        p_sp = q16_clamp(pitch_sp, -PID_MAX_RATE_DPS_Q16, PID_MAX_RATE_DPS_Q16);
    } else {
        r_sp = q16_clamp(q16_mul(PID_ANGLE_KP_Q16, roll_sp  - roll_deg),
                         -PID_MAX_RATE_DPS_Q16, PID_MAX_RATE_DPS_Q16);
        p_sp = q16_clamp(q16_mul(PID_ANGLE_KP_Q16, pitch_sp - pitch_deg),
                         -PID_MAX_RATE_DPS_Q16, PID_MAX_RATE_DPS_Q16);
    }
    q16_t y_sp = q16_clamp(yaw_sp_dps, -PID_MAX_YAW_DPS_Q16, PID_MAX_YAW_DPS_Q16);

    c->u_roll  = pid_rate_step(&c->roll,  r_sp, gyr_dps[0], PID_RP_KP_Q16,  PID_RP_KI_Q16,  PID_RP_KD_RATE_Q16);
    c->u_pitch = pid_rate_step(&c->pitch, p_sp, gyr_dps[1], PID_RP_KP_Q16,  PID_RP_KI_Q16,  PID_RP_KD_RATE_Q16);
    c->u_yaw   = pid_rate_step(&c->yaw,   y_sp, gyr_dps[2], PID_YAW_KP_Q16, PID_YAW_KI_Q16, PID_YAW_KD_RATE_Q16);

    ctrl_mix_quadx(true, c->thr_filt_us, c->u_roll, c->u_pitch, c->u_yaw, motors_out);
}
