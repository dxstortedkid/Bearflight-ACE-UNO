/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#if !defined(ESC_OUTPUT) || (ESC_OUTPUT != 0 && ESC_OUTPUT != 1)
#error "Choose the PlatformIO preview or bench environment"
#endif

enum
{
    MOTOR_COUNT = 4,
    IDLE_US = 1065,
    LIMIT_US = 1100,
    STEP_US = 5
};

/** Build a single-motor frame set. Invalid selections and out-of-range levels stop all outputs. */
void dshot_frames(uint16_t frames[MOTOR_COUNT], unsigned motor, unsigned level_us);

/** Request beacon tone 3 on one channel, leaving all others at STOP. */
void dshot_beep_frames(uint16_t frames[MOTOR_COUNT], unsigned motor);

#if ESC_OUTPUT
bool dshot_init(void);
void dshot_send(const uint16_t frames[MOTOR_COUNT]);
#endif
