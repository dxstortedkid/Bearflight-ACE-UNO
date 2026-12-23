/* SPDX-License-Identifier: GPL-3.0-only */
#include "ctrl.h"
#include <assert.h>
#include <stdio.h>

static uint32_t next(void)
{
    static uint32_t state = 42;
    state = state * 1664525U + 1013904223U;
    return state;
}

static q16_t input(int limit)
{
    return (int32_t)(next() % (uint32_t)(2 * limit * Q16_ONE)) - limit * Q16_ONE;
}

int main(void)
{
    Ctrl_t c;
    ctrl_reset(&c);
    uint16_t motor[4];
    q16_t zero[3] = {0};
    ctrl_mix_quadx(false, 2000, Q16_ONE, 0, 0, motor);
    for (unsigned j = 0; j < 4; ++j)
        assert(motor[j] == ESC_US_STOP);
    ctrl_mix_quadx(true, 1800, Q16_FROM_INT(300), 0, 0, motor);
    assert(motor[0] == 1800 + MIX_M1_R * 300 - 100);
    assert(motor[2] == 1800 + MIX_M3_R * 300 - 100);
    for (unsigned i = 0; i < 2500; ++i)
        ctrl_step_500hz(&c, true, true, 1700, Q16_FROM_INT(300), 0, 0, 0, 0, zero, motor);
    assert(c.roll.integ == PID_I_MAX_US_Q16);
    for (unsigned i = 0; i < 100; ++i)
        ctrl_step_500hz(&c, true, false, 1000, 0, 0, 0, 0, 0, zero, motor);
    assert(c.thr_filt_us == ESC_US_IDLE && !c.roll.integ && !c.u_roll);
    for (unsigned i = 0; i < 50000; ++i)
    {
        bool armed = i % 251 >= 3;
        uint16_t throttle = 900 + next() % 1201;
        q16_t r = input(300), p = input(300), y = input(300);
        q16_t roll = input(60), pitch = input(60), gyro[3];
        for (unsigned j = 0; j < 3; ++j)
            gyro[j] = input(2000);
        ctrl_step_500hz(&c, armed, i % 2, throttle, r, p, y, roll, pitch, gyro, motor);
        for (unsigned j = 0; j < 4; ++j)
            assert(armed ? motor[j] >= ESC_US_IDLE && motor[j] <= ESC_US_MAX_LIMIT
                         : motor[j] == ESC_US_STOP);
        assert(q16_abs(c.u_roll) <= PID_OUT_MAX_US_Q16 &&
               q16_abs(c.u_pitch) <= PID_OUT_MAX_US_Q16 && q16_abs(c.u_yaw) <= PID_OUT_MAX_US_Q16);
        assert(q16_abs(c.roll.integ) <= PID_I_MAX_US_Q16);
        if (!armed)
            assert(!c.roll.integ && !c.pitch.integ && !c.yaw.integ && c.yaw.prev_gyro == gyro[2]);
        printf("%u %u %u %u %d %d %d %d %d %d %u\n", motor[0], motor[1], motor[2], motor[3],
               c.u_roll, c.u_pitch, c.u_yaw, c.roll.integ, c.pitch.integ, c.yaw.integ,
               c.thr_filt_us);
    }
}
