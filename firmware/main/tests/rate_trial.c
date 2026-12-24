/* SPDX-License-Identifier: GPL-3.0-only */
#include "../tools/rate_trial.h"

static void ready(Trial *t, const q16_t gyro[3])
{
    const q16_t zero[3] = {0};
    uint16_t motor[4];
    trial_reset(t);
    trial_step(t, CARRY, false, 1500, zero, gyro, motor);
    for (int j = 0; j < 4; ++j)
        assert(motor[j] == ESC_US_STOP);
    t->reference.thr_filt_us = 1500;
}

int main(void)
{
    Trial t;
    uint16_t motor[4];
    q16_t zero[3] = {0}, out[3];
    /* A large collective correction still allows the full differential. */
    q16_t shift[] = {Q16_FROM_INT(200), Q16_FROM_INT(-100), Q16_FROM_INT(50)};
    assert(!mix_trial(1850, shift, motor));
    recover_axes(motor, out);
    for (int i = 0; i < 3; ++i)
        assert(out[i] == shift[i]);

    for (int sign = -1; sign <= 1; sign += 2)
    {
        /* Both axes below 350 us, combined span above 935 us. */
        q16_t rate[] = {Q16_FROM_INT(sign * 400), Q16_FROM_INT(sign * 400), 0};
        ready(&t, rate);
        trial_step(&t, CARRY | ANTI_WINDUP, true, 1500, zero, rate, motor);
        assert(t.clipped && t.blocked == 3 && !t.integral[0].value && !t.integral[1].remainder);
        ready(&t, rate);
        trial_step(&t, CARRY, true, 1500, zero, rate, motor);
        assert(t.clipped && !t.blocked && sign * t.integral[0].value < 0);

        /* Yaw alone hits its axis rail but fits the mixer. */
        rate[0] = rate[1] = 0;
        rate[2] = Q16_FROM_INT(sign * 350);
        ready(&t, rate);
        trial_step(&t, CARRY | ANTI_WINDUP, true, 1500, zero, rate, motor);
        assert(!t.clipped && t.blocked == 4 && !t.integral[2].value);

        /* An error opposed to an existing saturation must unwind I. */
        ready(&t, zero);
        t.integral[0].value = sign * PID_I_MAX_US_Q16;
        rate[0] = Q16_FROM_INT(sign * 10);
        rate[2] = 0;
        t.reference.roll.prev_gyro = Q16_FROM_INT(sign * 150);
        trial_step(&t, CARRY | ANTI_WINDUP, true, 1500, zero, rate, motor);
        assert(!t.blocked && q16_abs(t.integral[0].value) < PID_I_MAX_US_Q16);

        q16_t sp[] = {Q16_FROM_INT(sign * 100), 0, 0};
        ready(&t, zero);
        trial_step(&t, CARRY | FEEDFORWARD | RELAX, true, 1500, sp, zero, motor);
        recover_axes(motor, out);
        assert(t.relaxed == 1 && !t.integral[0].value && !t.reference.roll.d_filt);
        assert(q16_abs(out[0] - Q16_FROM_INT(sign * 115)) < Q16_ONE);
        t.integral[0] = (Integral){Q16_FROM_INT(-sign * 10), 123};
        trial_step(&t, CARRY | RELAX, true, 1500, sp, zero, motor);
        assert(!t.relaxed && q16_abs(t.integral[0].value) < Q16_FROM_INT(10));
        t.reference.thr_filt_us = ESC_US_IDLE;
        trial_step(&t, CARRY, true, ESC_US_IDLE, zero, zero, motor);
        assert(!t.integral[0].value && !t.integral[0].remainder && !t.smooth[0]);
    }
}
