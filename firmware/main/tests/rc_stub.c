/* SPDX-License-Identifier: GPL-3.0-only */
#include "fsm.h"
#include "rc.h"
#include <assert.h>

int main(void)
{
    RC_t rc;
    FSM_t f;
    FsmInputs in = {.cal_done = true,
                    .cal_ok = true,
                    .imu_healthy = true,
                    .level = true,
                    .still = true,
                    .throttle_low = true};
    assert(!rc_enabled());
    rc_init(&rc, 0);
    rc_flush_rx(&rc);
    fsm_init(&f);
    fsm_boot_complete(&f, true);
    fsm_step_500hz(&f, &in);

    for (unsigned i = 0; i < 256; ++i)
    {
        rc_rx_pump();
        rc_feed_byte(&rc, i, i);
        rc_poll(&rc);
        assert(!rc.link_ok && !rc.frame_valid && !rc.pkt_count);
        rc.link_ok = rc.frame_valid = true;
        rc.thr_us = 2000;
        rc_update_500hz(&rc, i);
        assert(!rc.link_ok && !rc.frame_valid && rc.thr_us == ESC_US_STOP);
        assert(!rc.roll_norm && !rc.pitch_norm && !rc.yaw_norm);
        in.link_ok = rc.link_ok;
        in.arm = i % 2 ? ARM_HIGH : ARM_LOW;
        fsm_step_500hz(&f, &in);
        assert(f.state == FSM_DISARMED && (f.prearm_mask & PREARM_RC_LOSS));
    }
}
