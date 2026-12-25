/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum
{
    TICK_US = 1000,
    RESERVE_US = 120,
    LOAD_TICKS = 500
};

typedef struct
{
    uint32_t runs, peak_us, violations;
} Profile;

typedef struct
{
    uint32_t tick, target, started, window, busy_us;
    uint32_t skipped, overruns, peak_us, load, deferred, merged, violations;
} Scheduler;

typedef struct
{
    void (*run)(void);
    uint32_t budget_us;
    Profile stats;
} Task;

typedef struct
{
    Task task;
    uint32_t period, due; /* Absolute tick; period zero selects event mode. */
    bool pending;
    uint32_t deferred, merged;
} Background;

/* Foreground only. Release gaps and pending ages must stay below 2^31 ticks. */
bool schedule_begin(Scheduler *s, uint32_t tick, uint32_t target, uint32_t now);
void schedule_end(Scheduler *s, uint32_t now);
void task_run(Scheduler *s, Task *task, uint32_t (*now)(void));
void task_request(Background *job, uint32_t tick);
void schedule_background(Scheduler *s, Background *jobs, size_t count, uint32_t limit_us,
                         uint32_t (*now)(void));
