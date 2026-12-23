/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

#include "ctrl.h"
#include "esc.h"
#include "fsm.h"
#include "gy91.h"
#include "rc.h"
#include "profile.h"

typedef struct
{
    uint32_t us, max_us;
    uint32_t cycles, max_cycles;
    uint32_t overruns;
    TickProfile profile;
} LoopStats;

typedef struct
{
    GY91_t imu;
    AccelCapture capture;
    RC_t rc;
    FSM_t fsm;
    Ctrl_t ctrl;
    ESC_t esc;
    bool acknowledge;
    bool telemetry_paused;
#if ACCEL_STORAGE
    bool storage_enabled;
    char pending_write;
#endif
    LoopStats stats;
} App;

void console_startup(App *app, bool external_clock);
RAM_FUNC void console_handle(App *app, char key);
void console_accel_step(App *app, bool valid);
RAM_FUNC void telemetry_print(App *app);
void profile_print(const App *app);
RAM_FUNC void flight_run(App *app);
