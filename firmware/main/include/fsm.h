/**
 * @file fsm.h
 * @brief Конечный автомат проверок и безопасности полёта (CALIB / DISARMED / ARMED / FAILSAFE).
 */
#ifndef FSM_H
#define FSM_H

#include "hw_regs.h"
#include "gy91.h"
#include "rc.h"

typedef enum {
    FSM_CALIBRATING = 0,
    FSM_DISARMED    = 1,
    FSM_ARMED       = 2,
    FSM_FAILSAFE    = 3
} FlightState_t;

#define PREARM_IMU_FAIL    (1U << 0U)
#define PREARM_RC_LOSS     (1U << 1U)
#define PREARM_THR_HIGH    (1U << 2U)
#define PREARM_NOT_LEVEL   (1U << 3U)
#define PREARM_GYRO_MOVING (1U << 4U)
#define PREARM_SW_LOCKOUT  (1U << 5U)

#define FAULT_IMU          (1U << 0U)
#define FAULT_RC_LOSS      (1U << 1U)
#define FAULT_CRASH_ANGLE  (1U << 2U)
#define FAULT_ESTOP        (1U << 3U)

typedef struct {
    FlightState_t state;
    bool          imu_ok;
    bool          arm_lockout;
    uint8_t       prearm_mask;
    uint8_t       fault_mask;
    uint16_t      crash_ticks;
} FSM_t;

void          fsm_init(FSM_t *f, bool imu_ok);
void          fsm_request_cal(FSM_t *f);
RAM_FUNC void fsm_estop(FSM_t *f);
RAM_FUNC void fsm_force_disarm(FSM_t *f);
RAM_FUNC void fsm_step_500hz(FSM_t *f, const GY91_t *imu, const RC_t *rc,
                             bool bench_mode, bool bench_arm_req);
RAM_FUNC bool fsm_led_pattern(const FSM_t *f, uint32_t tick_500hz);
const char   *fsm_state_name(FlightState_t st);

FORCE_INLINE bool fsm_is_armed(const FSM_t *f) {
    return (f->state == FSM_ARMED);
}

#endif /* FSM_H */
