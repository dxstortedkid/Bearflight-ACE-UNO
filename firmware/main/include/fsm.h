/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "compiler.h"

typedef enum
{
    FSM_BOOT,
    FSM_CALIBRATING,
    FSM_DISARMED,
    FSM_READY,
    FSM_ARMED,
    FSM_FAILSAFE,
    FSM_ERROR
} FlightState_t;

enum
{
    PREARM_IMU_FAIL = 1U << 0,
    PREARM_RC_LOSS = 1U << 1,
    PREARM_THR_HIGH = 1U << 2,
    PREARM_NOT_LEVEL = 1U << 3,
    PREARM_GYRO_MOVING = 1U << 4,
    PREARM_SW_LOCKOUT = 1U << 5
};

enum
{
    FAULT_IMU = 1U << 0,
    FAULT_RC_LOSS = 1U << 1,
    FAULT_CRASH_ANGLE = 1U << 2,
    FAULT_ESTOP = 1U << 3,
    FAULT_STATE = 1U << 4
};

typedef enum
{
    ARM_UNKNOWN,
    ARM_LOW,
    ARM_HIGH
} ArmSwitch;

typedef struct
{
    bool cal_done, cal_ok, imu_healthy;
    bool link_ok, throttle_low, level, still, over_tilt;
    ArmSwitch arm;
    bool acknowledge;
} FsmInputs;

typedef struct
{
    FlightState_t state;
    bool imu_detected;
    uint8_t prearm_mask, fault_mask, last_fault;
    uint16_t crash_ticks;
} FSM_t;

void fsm_init(FSM_t *f);
void fsm_boot_complete(FSM_t *f, bool imu_detected);
bool fsm_request_cal(FSM_t *f);
RAM_FUNC void fsm_estop(FSM_t *f);
RAM_FUNC void fsm_step_500hz(FSM_t *f, const FsmInputs *in);
const char *fsm_state_name(FlightState_t state);

FORCE_INLINE bool fsm_is_armed(const FSM_t *f)
{
    return f->state == FSM_ARMED;
}
