/* SPDX-License-Identifier: GPL-3.0-only */
#include "fsm.h"
#include "rc.h"
#include <assert.h>
#include <string.h>

static const FsmInputs idle = {.cal_done = true,
                               .cal_ok = true,
                               .imu_healthy = true,
                               .link_ok = true,
                               .arm = ARM_LOW,
                               .throttle_low = true,
                               .level = true,
                               .still = true};

static FSM_t calibrated(void)
{
    FSM_t f;
    fsm_init(&f);
    assert(f.state == FSM_BOOT);
    fsm_boot_complete(&f, true);
    assert(f.state == FSM_CALIBRATING);
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_DISARMED);
    return f;
}

static void arm(FSM_t *f)
{
    FsmInputs in = idle;
    fsm_step_500hz(f, &in);
    assert(f->state == FSM_READY && !fsm_is_armed(f));
    in.arm = ARM_HIGH;
    fsm_step_500hz(f, &in);
    assert(fsm_is_armed(f) && !fsm_request_cal(f));
}

static void rejected_requests(void)
{
    FSM_t f = calibrated();
    FsmInputs in = idle;
    in.link_ok = false;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_DISARMED && (f.prearm_mask & PREARM_RC_LOSS));
    in.link_ok = true;
    in.arm = ARM_HIGH;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_DISARMED && (f.prearm_mask & PREARM_SW_LOCKOUT));
    fsm_step_500hz(&f, &idle);
    in.arm = ARM_UNKNOWN;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_DISARMED);
    fsm_step_500hz(&f, &idle);
    in.arm = ARM_HIGH;
    in.throttle_low = false;
    fsm_step_500hz(&f, &in);
    assert(f.prearm_mask & PREARM_THR_HIGH);
    in.throttle_low = true;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_DISARMED);
    arm(&f);
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_DISARMED);
}

static void recovery(void)
{
    FSM_t f = calibrated();
    arm(&f);
    FsmInputs in = idle;
    in.imu_healthy = false;
    in.link_ok = false;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_FAILSAFE && f.fault_mask == (FAULT_IMU | FAULT_RC_LOSS));
    in = idle;
    in.arm = ARM_HIGH;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_FAILSAFE);
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_DISARMED && !f.fault_mask);
    assert(f.last_fault == (FAULT_IMU | FAULT_RC_LOSS));
    arm(&f);
    fsm_estop(&f);
    in = idle;
    in.acknowledge = true;
    in.link_ok = false;
    fsm_step_500hz(&f, &in);
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_FAILSAFE && f.fault_mask == FAULT_ESTOP);
    in.link_ok = true;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_DISARMED && !f.fault_mask && f.last_fault == FAULT_ESTOP);
}

static void calibration_errors(void)
{
    FSM_t f;
    fsm_init(&f);
    fsm_boot_complete(&f, false);
    assert(f.state == FSM_ERROR && !fsm_request_cal(&f));
    f = calibrated();
    assert(fsm_request_cal(&f));
    FsmInputs in = idle;
    in.cal_ok = false;
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_ERROR && fsm_request_cal(&f));
    fsm_estop(&f);
    assert(f.state == FSM_ERROR && fsm_request_cal(&f));
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_FAILSAFE && f.fault_mask == FAULT_ESTOP);
    f.state = (FlightState_t)99;
    assert(!strcmp(fsm_state_name(f.state), "UNKNOWN"));
    fsm_step_500hz(&f, &idle);
    assert(f.state == FSM_ERROR && !fsm_request_cal(&f));
}

static void tilt_delay(void)
{
    FSM_t f = calibrated();
    arm(&f);
    FsmInputs in = idle;
    in.arm = ARM_HIGH;
    in.over_tilt = true;
    in.level = false;
    for (unsigned i = 1; i < SAFE_CRASH_DEBOUNCE_TICKS; ++i)
        fsm_step_500hz(&f, &in);
    assert(fsm_is_armed(&f));
    fsm_step_500hz(&f, &in);
    assert(f.state == FSM_FAILSAFE && f.fault_mask == FAULT_CRASH_ANGLE);
}

static void stale_frame(void)
{
    RC_t rc = {0};
    uint32_t t = UINT32_MAX - 1000U;
    const uint8_t frame[] = {0x20, 0x40, 0xe8, 0x03, 0xdc, 0x05, 0xd0, 0x07, 0x4c, 0x04, 0x4d,
                             0x04, 0x4e, 0x04, 0x4f, 0x04, 0x50, 0x04, 0x51, 0x04, 0x52, 0x04,
                             0x53, 0x04, 0x54, 0x04, 0x55, 0x04, 0x56, 0x04, 0x55, 0xf9};
    for (unsigned i = 0; i < sizeof(frame); ++i)
        rc_feed_byte(&rc, frame[i], t);
    rc_update_500hz(&rc, t + RC_TIMEOUT_US - 1U);
    assert(rc.link_ok);
    rc_update_500hz(&rc, t + RC_TIMEOUT_US);
    assert(!rc.link_ok);
    rc_update_500hz(&rc, t + UINT32_C(0x80000000));
    assert(!rc.link_ok);
    rc_update_500hz(&rc, t);
    assert(!rc.link_ok);
    for (unsigned i = 0; i < sizeof(frame); ++i)
        rc_feed_byte(&rc, frame[i], t + 1U);
    rc_update_500hz(&rc, t + 1U);
    assert(rc.link_ok);
}

int main(void)
{
    rejected_requests();
    recovery();
    calibration_errors();
    tilt_delay();
    stale_frame();
}
