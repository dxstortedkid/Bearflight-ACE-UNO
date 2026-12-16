/**
 * @file ctrl.h
 * @brief Каскадный ПИД-регулятор в Q16.16 (ANGLE / ACRO, anti-windup) и микшер Quad-X.
 */
#ifndef CTRL_H
#define CTRL_H

#include <stdbool.h>
#include "tune_cfg.h"

typedef struct {
    q16_t integ;
    q16_t prev_gyro;
    q16_t d_filt;
} PID_Axis_t;

typedef struct {
    PID_Axis_t roll;
    PID_Axis_t pitch;
    PID_Axis_t yaw;
    q16_t      u_roll;
    q16_t      u_pitch;
    q16_t      u_yaw;
    uint16_t   thr_filt_us;
} Ctrl_t;

RAM_FUNC void ctrl_reset(Ctrl_t *c);

RAM_FUNC void ctrl_mix_quadx(bool armed, uint16_t thr_us,
                             q16_t u_roll, q16_t u_pitch, q16_t u_yaw,
                             uint16_t motors_out[ESC_MOTORS]);

RAM_FUNC void ctrl_step_500hz(Ctrl_t *c, bool armed, bool acro_mode, uint16_t thr_us,
                              q16_t roll_sp, q16_t pitch_sp, q16_t yaw_sp_dps,
                              q16_t roll_deg, q16_t pitch_deg, const q16_t gyr_dps[3],
                              uint16_t motors_out[ESC_MOTORS]);

#endif /* CTRL_H */
