/* SPDX-License-Identifier: GPL-3.0-only */
/* Characterization of v4.6, not acceptance criteria for the new FSM.
 * Run on a host without calling any peripheral initialization functions. */
#include "fsm.h"
#include <assert.h>
#include <stdio.h>

static void startup_without_frames(void)
{
    FSM_t f;
    GY91_t imu = {.cal_done = true, .cal_ok = true};
    RC_t rc = {0};
    rc.ch[RC_CH_THR] = ESC_US_STOP;
    fsm_init(&f, true);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_DISARMED && f.arm_lockout);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(!f.arm_lockout && (f.prearm_mask & PREARM_RC_LOSS));

    rc.ever_received = true;
    rc.last_pkt_us = 10000;
    rc.ch[RC_CH_ARM] = 2000;
    rc_update_500hz(&rc, rc.last_pkt_us);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_ARMED);
    puts("Startup: first valid ARM high accepted after a tick with no link");
}

static void held_request(void)
{
    FSM_t f;
    GY91_t imu = {.cal_done = true, .cal_ok = true};
    RC_t rc = {.link_ok = true};
    rc.ch[RC_CH_THR] = ESC_US_STOP;
    fsm_init(&f, true);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    rc.arm_sw = true;
    rc.ch[RC_CH_THR] = SAFE_ARM_THR_MAX_US + 1U;
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_DISARMED && (f.prearm_mask & PREARM_THR_HIGH));
    rc.ch[RC_CH_THR] = SAFE_ARM_THR_MAX_US;
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_ARMED);
    puts("Held request: clearing the throttle blocker allows arming without a new edge");

    rc.link_ok = false;
    imu.consec_spi_err = SAFE_MAX_CONSEC_SPI_ERR;
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_FAILSAFE && f.fault_mask == FAULT_IMU);
    puts("Concurrent IMU and RC failures: only IMU recorded in fault_mask");
}

static void stop_without_link(void)
{
    FSM_t f;
    GY91_t imu = {.cal_done = true, .cal_ok = true};
    RC_t rc = {0};
    rc.ch[RC_CH_THR] = ESC_US_STOP;
    fsm_init(&f, true);
    fsm_step_500hz(&f, &imu, &rc, false, false);
    fsm_estop(&f);
    assert(f.state == FSM_FAILSAFE && (f.fault_mask & FAULT_ESTOP));
    fsm_step_500hz(&f, &imu, &rc, false, false);
    assert(f.state == FSM_DISARMED && !f.fault_mask);
    puts("E-stop: cleared on the next tick without a fresh switch reading");
}

static void stale_frame(void)
{
    RC_t rc = {.ever_received = true, .last_pkt_us = UINT32_MAX - 1000U};
    rc.ch[RC_CH_THR] = ESC_US_STOP;
    rc_update_500hz(&rc, rc.last_pkt_us + RC_TIMEOUT_US - 1U);
    assert(rc.link_ok);
    rc_update_500hz(&rc, rc.last_pkt_us + RC_TIMEOUT_US);
    assert(!rc.link_ok);
    rc_update_500hz(&rc, rc.last_pkt_us + UINT32_C(0x7fffffff));
    assert(!rc.link_ok);
    rc_update_500hz(&rc, rc.last_pkt_us + UINT32_C(0x80000000));
    assert(rc.link_ok);
    puts("Receiver: stale data accepted again at age 2^31 us without a new frame");
}

int main(void)
{
    startup_without_frames();
    held_request();
    stop_without_link();
    stale_frame();
}
