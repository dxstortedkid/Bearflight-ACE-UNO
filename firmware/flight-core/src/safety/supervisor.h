/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    SAFE_BOOT,
    SAFE_CHECK,
    SAFE_INHIBITED,
    SAFE_READY,
    SAFE_ARMED,
    SAFE_FAULT,
    SAFE_FAILSAFE
} SafetyState;

enum
{
    BLOCK_IMU = 1U,
    BLOCK_CALIBRATION = 2U,
    BLOCK_RECEIVER = 4U,
    BLOCK_OUTPUT = 8U,
    BLOCK_THROTTLE = 16U
};

enum
{
    FAULT_STALE = 1U,
    FAULT_BUS = 2U,
    FAULT_SKIP = 4U,
    FAULT_DEADLINE = 8U,
    FAULT_BUDGET = 16U,
    FAULT_SAMPLE = 32U,
    FAULT_PROGRESS = 64U,
    FAULT_PERMISSION = 128U
};

/* Foreground snapshot. An absent input must remain false. The caller must
 * refresh these values before checking a prospective virtual publication. */
typedef struct
{
    uint32_t tick, target, now, sample_time, faults;
    bool imu_valid, calibrated, receiver_valid, output_enabled;
    bool throttle_low, arm, acknowledge;
} SafetyInput;

typedef struct
{
    SafetyState state;
    uint32_t tick, generation, blocks, active, latched, history;
    uint32_t progress, grants;
    bool evaluated, previous_ack;
} Safety;

void safety_update(Safety *s, const SafetyInput *in);
bool safety_permit(const Safety *s, const SafetyInput *in, uint32_t generation);
/* Consume the evaluation once. This is a progress witness only; no WDT access. */
bool safety_finish(Safety *s, uint32_t tick, uint32_t faults);
