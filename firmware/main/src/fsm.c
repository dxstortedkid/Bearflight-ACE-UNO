/* SPDX-License-Identifier: GPL-3.0-only */
#include "fsm.h"
#include "tune_cfg.h"

static RAM_FUNC void fault(FSM_t *f, FlightState_t state, uint8_t causes)
{
    f->fault_mask |= causes;
    f->last_fault = f->fault_mask;
    f->state = state;
    f->crash_ticks = 0;
}

void fsm_init(FSM_t *f)
{
    *f = (FSM_t){.state = FSM_BOOT};
}

void fsm_boot_complete(FSM_t *f, bool imu_detected)
{
    if (f->state != FSM_BOOT)
        return;
    f->imu_detected = imu_detected;
    if (imu_detected)
        f->state = FSM_CALIBRATING;
    else
        fault(f, FSM_ERROR, FAULT_IMU);
}

bool fsm_request_cal(FSM_t *f)
{
    bool retry = (f->state == FSM_ERROR || f->state == FSM_FAILSAFE) &&
                 (f->fault_mask & FAULT_IMU) && !(f->fault_mask & FAULT_STATE);
    if (!f->imu_detected || (!retry && f->state != FSM_DISARMED && f->state != FSM_READY))
        return false;
    f->state = FSM_CALIBRATING;
    f->prearm_mask = 0;
    return true;
}

RAM_FUNC void fsm_estop(FSM_t *f)
{
    /* An interrupted calibration must be repeated before recovery. */
    bool interrupted = f->state == FSM_CALIBRATING || f->state == FSM_BOOT;
    FlightState_t next = interrupted || f->state == FSM_ERROR ? FSM_ERROR : FSM_FAILSAFE;
    fault(f, next, FAULT_ESTOP | (interrupted ? FAULT_IMU : 0));
}

static RAM_FUNC uint8_t blockers(const FsmInputs *in)
{
    uint8_t mask = 0;
    if (!in->imu_healthy)
        mask |= PREARM_IMU_FAIL;
    if (!in->link_ok)
        mask |= PREARM_RC_LOSS;
    if (!in->throttle_low)
        mask |= PREARM_THR_HIGH;
    if (!in->level)
        mask |= PREARM_NOT_LEVEL;
    if (!in->still)
        mask |= PREARM_GYRO_MOVING;
    return mask;
}

RAM_FUNC void fsm_step_500hz(FSM_t *f, const FsmInputs *in)
{
    if (f->state == FSM_BOOT || f->state == FSM_ERROR)
        return;
    if (f->state == FSM_CALIBRATING)
    {
        if (!in->cal_done)
            return;
        if (!in->cal_ok)
        {
            fault(f, FSM_ERROR, FAULT_IMU);
            return;
        }
        f->fault_mask &= (uint8_t)~FAULT_IMU;
        f->state = f->fault_mask ? FSM_FAILSAFE : FSM_DISARMED;
        return;
    }

    f->prearm_mask = blockers(in);
    bool low = in->link_ok && in->arm == ARM_LOW;
    switch (f->state)
    {
    case FSM_DISARMED:
    case FSM_READY:
        /* READY records a qualified LOW. A rejected HIGH cannot be queued. */
        if (!in->imu_healthy)
            fault(f, FSM_FAILSAFE, FAULT_IMU);
        else if (!f->prearm_mask && low)
            f->state = FSM_READY;
        else if (!f->prearm_mask && f->state == FSM_READY && in->arm == ARM_HIGH)
            f->state = FSM_ARMED;
        else
        {
            if (!low)
                f->prearm_mask |= PREARM_SW_LOCKOUT;
            f->state = FSM_DISARMED;
        }
        break;

    case FSM_ARMED:
    {
        uint8_t causes = 0;
        if (!in->imu_healthy)
            causes |= FAULT_IMU;
        if (!in->link_ok)
            causes |= FAULT_RC_LOSS;
        if (!in->over_tilt)
            f->crash_ticks = 0;
        else if (++f->crash_ticks >= SAFE_CRASH_DEBOUNCE_TICKS)
            causes |= FAULT_CRASH_ANGLE;
        if (causes)
            fault(f, FSM_FAILSAFE, causes);
        else if (low)
        {
            f->crash_ticks = 0;
            f->state = FSM_DISARMED;
        }
        break;
    }
    case FSM_FAILSAFE:
        if (!in->imu_healthy)
            fault(f, FSM_FAILSAFE, FAULT_IMU);
        if (!low || f->prearm_mask)
            break;
        if ((f->fault_mask & FAULT_ESTOP) && !in->acknowledge)
            break;
        f->fault_mask = 0;
        f->state = FSM_DISARMED;
        break;
    default:
        fault(f, FSM_ERROR, FAULT_STATE);
        break;
    }
}

const char *fsm_state_name(FlightState_t state)
{
    switch (state)
    {
    case FSM_BOOT:
        return "BOOT";
    case FSM_CALIBRATING:
        return "CALIB";
    case FSM_DISARMED:
        return "DISARMED";
    case FSM_READY:
        return "READY";
    case FSM_ARMED:
        return "ARMED";
    case FSM_FAILSAFE:
        return "FAILSAFE";
    case FSM_ERROR:
        return "ERROR";
    default:
        return "UNKNOWN";
    }
}
