/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "ctrl.h"
#include "integral.h"
#include <assert.h>

/* ACRO experiments only. The production controller runs in parallel on the
 * same rates to supply D, throttle slew, inactive behavior and a PI reference. */
enum
{
    CARRY = 1,
    ANTI_WINDUP = 2,
    FEEDFORWARD = 4,
    RELAX = 8
};

typedef struct
{
    Ctrl_t reference;
    Integral integral[3];
    q16_t smooth[3];
    unsigned blocked, relaxed;
    bool clipped;
} Trial;

static inline void trial_reset(Trial *t)
{
    *t = (Trial){0};
    ctrl_reset(&t->reference);
}

/* Invert the configured Quad-X sign matrix. A common shift cancels. */
static inline void recover_axes(const uint16_t m[4], q16_t out[3])
{
    const int scale = Q16_ONE / 4;
    out[0] = (MIX_M1_R * m[0] + MIX_M2_R * m[1] + MIX_M3_R * m[2] + MIX_M4_R * m[3]) * scale;
    out[1] = (MIX_M1_P * m[0] + MIX_M2_P * m[1] + MIX_M3_P * m[2] + MIX_M4_P * m[3]) * scale;
    out[2] = (MIX_M1_Y * m[0] + MIX_M2_Y * m[1] + MIX_M3_Y * m[2] + MIX_M4_Y * m[3]) * scale;
}

static inline bool mix_trial(uint16_t throttle, const q16_t request[3], uint16_t motor[4])
{
    q16_t u[3];
    for (int i = 0; i < 3; ++i)
        u[i] = q16_clamp(request[i], -PID_OUT_MAX_US_Q16, PID_OUT_MAX_US_Q16);
    ctrl_mix_quadx(true, throttle, u[0], u[1], u[2], motor);
    const q16_t half = Q16_FROM_INT(ESC_US_MAX_LIMIT - ESC_US_IDLE) / 2;
    for (int i = 0; i < 3; ++i)
        if (q16_abs(u[i]) + q16_abs(u[(i + 1) % 3]) > half)
            return true;
    return false;
}

static inline void trial_step(Trial *t, unsigned mode, bool armed, uint16_t throttle,
                              const q16_t target[3], const q16_t rate[3], uint16_t motor[4])
{
    Ctrl_t *c = &t->reference;
    uint16_t original[4];
    ctrl_step_500hz(c, armed, true, throttle, target[0], target[1], target[2], 0, 0, rate,
                    original);
    t->blocked = t->relaxed = 0;
    t->clipped = false;
    if (!armed || c->thr_filt_us <= ESC_US_IDLE + 20U)
    {
        for (int i = 0; i < 3; ++i)
        {
            t->integral[i] = (Integral){0};
            t->smooth[i] = target[i];
        }
        for (int j = 0; j < 4; ++j)
            motor[j] = original[j];
        return;
    }

    PID_Axis_t *axis[] = {&c->roll, &c->pitch, &c->yaw};
    const q16_t reference[] = {c->u_roll, c->u_pitch, c->u_yaw};
    Integral next[3];
    q16_t request[3], error[3];
    for (int i = 0; i < 3; ++i)
    {
        bool yaw = i == 2;
        const q16_t bound = yaw ? PID_MAX_YAW_DPS_Q16 : PID_MAX_RATE_DPS_Q16;
        assert(q16_abs(target[i]) <= bound);
        error[i] = target[i] - rate[i];
        assert(q16_abs(error[i]) <= I_ERROR_MAX);
        q16_t p = q16_mul(yaw ? PID_YAW_KP_Q16 : PID_RP_KP_Q16, error[i]);
        q16_t d = -q16_mul(yaw ? PID_YAW_KD_RATE_Q16 : PID_RP_KD_RATE_Q16, axis[i]->d_filt);
        q16_t sum = p + d + axis[i]->integ;
        assert(q16_clamp(sum, -PID_OUT_MAX_US_Q16, PID_OUT_MAX_US_Q16) == reference[i]);

        Integral old = t->integral[i];
        q16_t change = (target[i] - t->smooth[i]) / 10;
        t->smooth[i] += change;
        bool growing = !old.value || (old.value > 0) == (error[i] > 0);
        if (!(mode & CARRY))
            next[i] = (Integral){axis[i]->integ, 0};
        else if ((mode & RELAX) && !yaw && growing &&
                 q16_abs(target[i] - t->smooth[i]) > Q16_FROM_INT(15))
        {
            next[i] = old;
            t->relaxed |= 1U << i;
        }
        else
            next[i] = integral_next(old, error[i], yaw ? I_YAW : I_RP);
        q16_t ff = (mode & FEEDFORWARD) && !yaw ? 5 * change : 0;
        request[i] = p + d + next[i].value + ff;
    }
    t->clipped = mix_trial(c->thr_filt_us, request, motor);
    if (mode & ANTI_WINDUP)
    {
        q16_t achieved[3];
        recover_axes(motor, achieved);
        for (int i = 0; i < 3; ++i)
        {
            q16_t loss = request[i] - achieved[i];
            /* Ignore integer motor quantization. Permit integration back
             * toward the available range, even if another axis is limited. */
            if ((loss > Q16_ONE && error[i] > 0) || (loss < -Q16_ONE && error[i] < 0))
            {
                request[i] += t->integral[i].value - next[i].value;
                next[i] = t->integral[i];
                t->blocked |= 1U << i;
            }
        }
        if (t->blocked)
            t->clipped = mix_trial(c->thr_filt_us, request, motor);
    }
    for (int i = 0; i < 3; ++i)
        t->integral[i] = next[i];
    if (!mode)
        for (int j = 0; j < 4; ++j)
            assert(motor[j] == original[j]);
}
