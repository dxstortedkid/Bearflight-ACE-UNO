/**
 * @file tune_cfg.h
 * @brief Автоматический пересчёт человеческих настроек из user_config.h
 *        в целочисленные константы Q16.16, микросекунды и такты на этапе компиляции.
 *        Обычно править этот файл НЕ требуется — все настройки в user_config.h.
 */
#ifndef TUNE_CFG_H
#define TUNE_CFG_H

#include "hw_regs.h"
#include "user_config.h"

/* === Проверки корректности настроек при компиляции === */
#if (CFG_LOOP_FREQ_HZ < 100) || (CFG_LOOP_FREQ_HZ > 1000)
#error "CFG_LOOP_FREQ_HZ должен быть в диапазоне 100..1000 Гц"
#endif
#if (CFG_IMU_YAW_ROT_DEG != 0) && (CFG_IMU_YAW_ROT_DEG != 90) && \
    (CFG_IMU_YAW_ROT_DEG != 180) && (CFG_IMU_YAW_ROT_DEG != 270)
#error "CFG_IMU_YAW_ROT_DEG должен быть 0, 90, 180 или 270"
#endif
#if (CFG_RC_CH_ROLL < 1 || CFG_RC_CH_ROLL > 10) || (CFG_RC_CH_PITCH < 1 || CFG_RC_CH_PITCH > 10) || \
    (CFG_RC_CH_THROTTLE < 1 || CFG_RC_CH_THROTTLE > 10) || (CFG_RC_CH_YAW < 1 || CFG_RC_CH_YAW > 10) || \
    (CFG_RC_CH_ARM < 1 || CFG_RC_CH_ARM > 10) || (CFG_RC_CH_MODE < 1 || CFG_RC_CH_MODE > 10)
#error "Номера каналов пульта CFG_RC_CH_* должны быть от 1 до 10"
#endif
#if (CFG_MOTOR_RR_CH < 1 || CFG_MOTOR_RR_CH > 4) || (CFG_MOTOR_FR_CH < 1 || CFG_MOTOR_FR_CH > 4) || \
    (CFG_MOTOR_RL_CH < 1 || CFG_MOTOR_RL_CH > 4) || (CFG_MOTOR_FL_CH < 1 || CFG_MOTOR_FL_CH > 4)
#error "CFG_MOTOR_*_CH должны быть от 1 до 4 (1=D3, 2=D5, 3=D6, 4=D9)"
#endif
#if (((1U << (CFG_MOTOR_RR_CH)) | (1U << (CFG_MOTOR_FR_CH)) | \
      (1U << (CFG_MOTOR_RL_CH)) | (1U << (CFG_MOTOR_FL_CH))) != 0x1EU)
#error "CFG_MOTOR_RR/FR/RL/FL_CH не должны повторяться (нужны все 4 канала: 1, 2, 3, 4)"
#endif

/* === 1. Цикл управления и UART === */
#define SYS_CLK_HZ                (32000000UL)
#define LOOP_FREQ_HZ              ((uint32_t)(CFG_LOOP_FREQ_HZ))
#define LOOP_PERIOD_US            (1000000UL / LOOP_FREQ_HZ)
#define LOOP_DT_SEC               (1.0 / (double)(CFG_LOOP_FREQ_HZ))
#define LOOP_DT_Q16               Q16_FROM_FLOAT(LOOP_DT_SEC)

#define UART_BAUD_DIV             ((SYS_CLK_HZ + ((uint32_t)(CFG_UART_BAUD) / 2UL)) / (uint32_t)(CFG_UART_BAUD))
#define TELEM_DIV_TICKS           ((CFG_TELEM_FREQ_HZ > 0) ? (LOOP_FREQ_HZ / (uint32_t)(CFG_TELEM_FREQ_HZ)) : LOOP_FREQ_HZ)

/* === 2. Фильтры GY-91 (alpha = 2*pi*fc / (2*pi*fc + fs)) === */
#define CFG_TWO_PI                (6.28318530718)
#define IMU_LPF_ALPHA_Q16         Q16_FROM_FLOAT((CFG_TWO_PI * (CFG_IMU_LPF_CUTOFF_HZ)) / \
                                                 (CFG_TWO_PI * (CFG_IMU_LPF_CUTOFF_HZ) + (double)(CFG_LOOP_FREQ_HZ)))
#define COMP_GAMMA_Q16            Q16_FROM_FLOAT(LOOP_DT_SEC / (((double)(CFG_COMP_TAU_MS) / 1000.0) + LOOP_DT_SEC))
#define GIMBAL_YZ_MIN_Q16         Q16_FROM_FLOAT(CFG_GIMBAL_MIN_G)
#define BARO_LPF_SHIFT            (4U)
#define BARO_VZ_LPF_SHIFT         (3U)
#define BARO_ENABLED              ((CFG_ENABLE_BARO != 0) && (CFG_MPU_CS_ON_D8 == 0))
#define IMU_TRIM_ROLL_Q16         Q16_FROM_FLOAT(CFG_TRIM_ROLL_DEG)
#define IMU_TRIM_PITCH_Q16        Q16_FROM_FLOAT(CFG_TRIM_PITCH_DEG)
#define IMU_CAL_MAX_SPREAD        ((int32_t)(CFG_CAL_MAX_SPREAD_LSB))
#define MIX_DESAT_ENABLED         ((CFG_MIX_DESAT_ENABLE) != 0)

/* === 3. Приёмник FlySky FS-A8S (i-BUS 115200 8N1) === */
#define RC_BAUD_DIV               ((SYS_CLK_HZ + 57600UL) / 115200UL)
#define RC_CHANNELS               (10U)
#define RC_TIMEOUT_US             ((uint32_t)(CFG_RC_FAILSAFE_MS) * 1000UL)
#define RC_FRAME_GAP_US           (3000UL)

#define RC_CH_ROLL                ((uint32_t)(CFG_RC_CH_ROLL     - 1))
#define RC_CH_PITCH               ((uint32_t)(CFG_RC_CH_PITCH    - 1))
#define RC_CH_THR                 ((uint32_t)(CFG_RC_CH_THROTTLE - 1))
#define RC_CH_YAW                 ((uint32_t)(CFG_RC_CH_YAW      - 1))
#define RC_CH_ARM                 ((uint32_t)(CFG_RC_CH_ARM      - 1))
#define RC_CH_MODE                ((uint32_t)(CFG_RC_CH_MODE     - 1))

#define RC_SW_LOW_US              (1300U)
#define RC_SW_HIGH_US             (1700U)
#define RC_DEADBAND_US            (CFG_RC_STICK_DEADBAND_US)
#define RC_YAW_DEADBAND_US        (CFG_RC_YAW_DEADBAND_US)
#define RC_THR_ZERO_US            (1020U)

#define RC_ROLL_SIGN              ((CFG_RC_INV_ROLL)  ? (-1) : (+1))
#define RC_PITCH_SIGN             ((CFG_RC_INV_PITCH) ? (-1) : (+1))
#define RC_YAW_SIGN               ((CFG_RC_INV_YAW)   ? (-1) : (+1))

#define RC_MAX_TILT_DEG_Q16       Q16_FROM_FLOAT(CFG_RC_MAX_TILT_DEG)
#define RC_MAX_ACRO_DPS_Q16       Q16_FROM_FLOAT(CFG_RC_MAX_ACRO_DPS)
#define RC_MAX_YAW_DPS_Q16        Q16_FROM_FLOAT(CFG_RC_MAX_YAW_DPS)

/* === 4. Пороги безопасности конечного автомата (FSM) === */
#define PCT_TO_US(pct)            ((uint16_t)(1000.0 + ((double)(pct) * 10.0) + 0.5))
#define SAFE_ARM_THR_MAX_US       PCT_TO_US(CFG_SAFE_ARM_MAX_THR_PCT)
#define SAFE_MAX_ARM_TILT_Q16     Q16_FROM_FLOAT(CFG_SAFE_ARM_MAX_TILT_DEG)
#define SAFE_MAX_ARM_GYRO_Q16     Q16_FROM_FLOAT(CFG_SAFE_ARM_MAX_GYRO_DPS)
#define SAFE_CRASH_ANGLE_Q16      Q16_FROM_FLOAT(CFG_SAFE_CRASH_ANGLE_DEG)
#define SAFE_CRASH_DEBOUNCE_TICKS ((uint16_t)(((uint32_t)(CFG_SAFE_CRASH_DELAY_MS) * LOOP_FREQ_HZ) / 1000UL))
#define SAFE_MAX_CONSEC_SPI_ERR   ((uint16_t)(CFG_SAFE_MAX_SPI_ERR))

/* === 5. Каскадный ПИД-регулятор (в формате Q16.16) === */
#define PID_ANGLE_KP_Q16          Q16_FROM_FLOAT(CFG_PID_ANGLE_P)
#define PID_MAX_RATE_DPS_Q16      Q16_FROM_FLOAT(CFG_PID_MAX_RATE_DPS)
#define PID_MAX_YAW_DPS_Q16       Q16_FROM_FLOAT(CFG_PID_MAX_YAW_DPS)

#define PID_RP_KP_Q16             Q16_FROM_FLOAT(CFG_PID_RP_P)
#define PID_RP_KI_Q16             Q16_FROM_FLOAT(CFG_PID_RP_I)
#define PID_RP_KD_RATE_Q16        Q16_FROM_FLOAT((CFG_PID_RP_D) * (double)(CFG_LOOP_FREQ_HZ))

#define PID_YAW_KP_Q16            Q16_FROM_FLOAT(CFG_PID_YAW_P)
#define PID_YAW_KI_Q16            Q16_FROM_FLOAT(CFG_PID_YAW_I)
#define PID_YAW_KD_RATE_Q16       Q16_FROM_FLOAT((CFG_PID_YAW_D) * (double)(CFG_LOOP_FREQ_HZ))

#define PID_D_LPF_ALPHA_Q16       Q16_FROM_FLOAT((CFG_TWO_PI * (CFG_PID_D_LPF_CUTOFF_HZ)) / \
                                                 (CFG_TWO_PI * (CFG_PID_D_LPF_CUTOFF_HZ) + (double)(CFG_LOOP_FREQ_HZ)))
#define PID_I_MAX_US_Q16          Q16_FROM_FLOAT((double)(CFG_PID_I_LIMIT_PCT)   * 10.0)
#define PID_OUT_MAX_US_Q16        Q16_FROM_FLOAT((double)(CFG_PID_OUT_LIMIT_PCT) * 10.0)

/* === 6. Моторы и ESC === */
#define ESC_MOTORS                (4U)
#define ESC_US_STOP               (1000U)
#define ESC_US_IDLE               PCT_TO_US(CFG_ESC_IDLE_PCT)
#define ESC_US_MAX_PILOT          PCT_TO_US(CFG_ESC_MAX_PILOT_PCT)
#define ESC_US_MAX_LIMIT          (2000U)
#define ESC_SLEW_ENABLE_DEFAULT   ((CFG_ESC_SLEW_ENABLE) != 0)
#define ESC_SLEW_US_PER_TICK      ((uint16_t)(((double)(ESC_US_MAX_LIMIT - ESC_US_IDLE) * 1000.0) / \
                                              ((double)(CFG_ESC_RAMP_MS) * (double)(CFG_LOOP_FREQ_HZ)) + 0.5))

/* Индексы физических выходов (0=D3, 1=D5, 2=D6, 3=D9) для логических лучей M1..M4 */
#define ESC_CH_IDX_RR             ((uint8_t)(CFG_MOTOR_RR_CH - 1))
#define ESC_CH_IDX_FR             ((uint8_t)(CFG_MOTOR_FR_CH - 1))
#define ESC_CH_IDX_RL             ((uint8_t)(CFG_MOTOR_RL_CH - 1))
#define ESC_CH_IDX_FL             ((uint8_t)(CFG_MOTOR_FL_CH - 1))

/* Флаги программного реверса направления вращения (DShot300 cmd 20/21) */
#define ESC_REV_RR                ((CFG_MOTOR_RR_REV) != 0)
#define ESC_REV_FR                ((CFG_MOTOR_FR_REV) != 0)
#define ESC_REV_RL                ((CFG_MOTOR_RL_REV) != 0)
#define ESC_REV_FL                ((CFG_MOTOR_FL_REV) != 0)

/* === 7. Матрица микширования Quad-X === */
#define MIX_M1_P (CFG_MIX_M1_PITCH)
#define MIX_M1_R (CFG_MIX_M1_ROLL)
#define MIX_M2_P (CFG_MIX_M2_PITCH)
#define MIX_M2_R (CFG_MIX_M2_ROLL)
#define MIX_M3_P (CFG_MIX_M3_PITCH)
#define MIX_M3_R (CFG_MIX_M3_ROLL)
#define MIX_M4_P (CFG_MIX_M4_PITCH)
#define MIX_M4_R (CFG_MIX_M4_ROLL)

/* +Yaw (CCW, поворот влево) создают CW-моторы (по 3-му закону Ньютона):
 *   Props-Out (1): CW = M2(FR), M3(RL) -> +1;  CCW = M1(RR), M4(FL) -> -1
 *   Props-In  (0): CW = M1(RR), M4(FL) -> +1;  CCW = M2(FR), M3(RL) -> -1 */
#if CFG_PROPS_OUT
#define MIX_M1_Y (-1)
#define MIX_M2_Y (+1)
#define MIX_M3_Y (+1)
#define MIX_M4_Y (-1)
#else
#define MIX_M1_Y (+1)
#define MIX_M2_Y (-1)
#define MIX_M3_Y (-1)
#define MIX_M4_Y (+1)
#endif

#endif /* TUNE_CFG_H */
