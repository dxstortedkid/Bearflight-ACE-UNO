/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#include "ctrl.h"
#include "esc.h"
#include "fsm.h"

typedef struct
{
    bool enabled;
    bool arm_requested;
    bool direct;
    uint8_t motor; /* Zero selects all motors, otherwise 1..ESC_MOTORS. */
    uint16_t throttle_us;
} Bench;

typedef struct
{
    uint32_t us, max_us;
    uint32_t cycles, max_cycles;
    uint32_t overruns;
} LoopStats;

typedef struct
{
    GY91_t imu;
    RC_t rc;
    FSM_t fsm;
    Ctrl_t ctrl;
    ESC_t esc;
    Bench bench;
    LoopStats stats;
} App;

typedef enum
{
    KEEP_DEADLINE,
    RESYNC_DEADLINE
} CommandResult;

void console_startup(App *app, bool external_clock);
RAM_FUNC CommandResult console_handle(App *app, char key);
RAM_FUNC void telemetry_print(App *app);
RAM_FUNC void flight_run(App *app);
