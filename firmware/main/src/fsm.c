/**
 * @file fsm.c
 * @brief Реализация конечного автомата безопасности и предполётных проверок БПЛА (SRAM).
 */
#include "fsm.h"
#include "tune_cfg.h"

void fsm_init(FSM_t *f, bool imu_ok) {
    f->imu_ok      = imu_ok;
    f->arm_lockout = true;
    f->prearm_mask = 0U;
    f->fault_mask  = imu_ok ? 0U : FAULT_IMU;
    f->crash_ticks = 0U;
    f->state       = imu_ok ? FSM_CALIBRATING : FSM_FAILSAFE;
}

void fsm_request_cal(FSM_t *f) {
    if (f->state == FSM_ARMED || !f->imu_ok) return;
    f->fault_mask  &= (uint8_t)(~FAULT_IMU);
    f->arm_lockout  = true;
    f->crash_ticks  = 0U;
    f->state        = FSM_CALIBRATING;
}

RAM_FUNC void fsm_estop(FSM_t *f) {
    f->fault_mask |= FAULT_ESTOP;
    f->arm_lockout = true;
    f->crash_ticks = 0U;
    f->state       = FSM_FAILSAFE;
}

RAM_FUNC void fsm_force_disarm(FSM_t *f) {
    f->arm_lockout = true;
    f->crash_ticks = 0U;
    if (f->state == FSM_ARMED) f->state = FSM_DISARMED;
}

const char *fsm_state_name(FlightState_t st) {
    switch (st) {
        case FSM_CALIBRATING: return "CALIB";
        case FSM_ARMED:       return "ARMED";
        case FSM_FAILSAFE:    return "FAILSAFE";
        default:              return "DISARMED";
    }
}

RAM_FUNC void fsm_step_500hz(FSM_t *f, const GY91_t *imu, const RC_t *rc,
                             bool bench_mode, bool bench_arm_req) {
    if (f->state == FSM_CALIBRATING) {
        if (imu->cal_done) {
            if (imu->cal_ok) {
                f->fault_mask &= (uint8_t)(~FAULT_IMU);
                f->state = (f->fault_mask == 0U) ? FSM_DISARMED : FSM_FAILSAFE;
            } else {
                f->fault_mask |= FAULT_IMU;
                f->state       = FSM_FAILSAFE;
            }
        }
        return;
    }

    bool imu_healthy = f->imu_ok && imu->cal_ok && (imu->consec_spi_err < SAFE_MAX_CONSEC_SPI_ERR);
    if (!imu_healthy) f->fault_mask |= FAULT_IMU;

    bool level_ok  = (q16_abs(imu->roll_deg)  <= SAFE_MAX_ARM_TILT_Q16) &&
                     (q16_abs(imu->pitch_deg) <= SAFE_MAX_ARM_TILT_Q16);
    bool still_ok  = (q16_abs(imu->gyr_dps[0]) <= SAFE_MAX_ARM_GYRO_Q16) &&
                     (q16_abs(imu->gyr_dps[1]) <= SAFE_MAX_ARM_GYRO_Q16) &&
                     (q16_abs(imu->gyr_dps[2]) <= SAFE_MAX_ARM_GYRO_Q16);
    bool over_tilt = (q16_abs(imu->roll_deg)  > SAFE_CRASH_ANGLE_Q16) ||
                     (q16_abs(imu->pitch_deg) > SAFE_CRASH_ANGLE_Q16);

    bool arm_req = bench_mode ? bench_arm_req : (rc->link_ok && rc->arm_sw);
    bool thr_low = bench_mode ? true          : (rc->ch[RC_CH_THR] <= SAFE_ARM_THR_MAX_US);

    if ((f->state != FSM_ARMED) && !arm_req) {
        f->arm_lockout = false;
    }

    uint8_t pm = 0U;
    if (!imu_healthy)                pm |= PREARM_IMU_FAIL;
    if (!bench_mode && !rc->link_ok) pm |= PREARM_RC_LOSS;
    if (!thr_low)                    pm |= PREARM_THR_HIGH;
    if (!level_ok)                   pm |= PREARM_NOT_LEVEL;
    if (!still_ok)                   pm |= PREARM_GYRO_MOVING;
    if (f->arm_lockout)              pm |= PREARM_SW_LOCKOUT;
    f->prearm_mask = pm;

    switch (f->state) {
        case FSM_DISARMED:
            f->crash_ticks = 0U;
            if (!imu_healthy) {
                f->arm_lockout = true;
                f->state       = FSM_FAILSAFE;
            } else if (arm_req && (pm == 0U)) {
                f->state = FSM_ARMED;
            }
            break;

        case FSM_ARMED:
            if (!imu_healthy) {
                f->fault_mask |= FAULT_IMU;
                f->arm_lockout = true;
                f->state       = FSM_FAILSAFE;
            } else if (!bench_mode && !rc->link_ok) {
                f->fault_mask |= FAULT_RC_LOSS;
                f->arm_lockout = true;
                f->state       = FSM_FAILSAFE;
            } else if (!arm_req) {
                f->crash_ticks = 0U;
                f->state       = FSM_DISARMED;
            } else if (over_tilt) {
                if (++f->crash_ticks >= SAFE_CRASH_DEBOUNCE_TICKS) {
                    f->fault_mask |= FAULT_CRASH_ANGLE;
                    f->arm_lockout = true;
                    f->state       = FSM_FAILSAFE;
                }
            } else {
                f->crash_ticks = 0U;
            }
            break;

        case FSM_FAILSAFE:
            f->crash_ticks = 0U;
            if (!arm_req) {
                f->fault_mask &= (uint8_t)(~FAULT_ESTOP);
                if (imu_healthy)               f->fault_mask &= (uint8_t)(~FAULT_IMU);
                if (bench_mode || rc->link_ok) f->fault_mask &= (uint8_t)(~FAULT_RC_LOSS);
                if (level_ok)                  f->fault_mask &= (uint8_t)(~FAULT_CRASH_ANGLE);

                if ((f->fault_mask == 0U) && thr_low) {
                    f->state = FSM_DISARMED;
                }
            }
            break;

        default:
            f->state = FSM_FAILSAFE;
            break;
    }
}

RAM_FUNC bool fsm_led_pattern(const FSM_t *f, uint32_t tick_500hz) {
    if (f->state == FSM_ARMED)       return true;
    if (f->state == FSM_CALIBRATING) return ((tick_500hz % 100U) < 50U);
    if (f->state == FSM_FAILSAFE)    return ((tick_500hz % 50U)  < 25U);
    uint32_t p = tick_500hz % 500U;
    if (f->prearm_mask == 0U) return (p < 80U);
    return (p < 50U) || (p >= 100U && p < 150U);
}
