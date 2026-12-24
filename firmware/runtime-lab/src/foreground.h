/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "deadline.h"
#include <stdbool.h>
#include <stddef.h>

/* Foreground-owned state. A coherent input snapshot is supplied by the caller. */
typedef struct
{
    uint64_t expires_us;
    uint32_t sequence;
    bool seen, fresh;
} LabInput;

/**
 * Check expiry even without a new observation. Return true once per eligible sample.
 * The producer advances its sequence for each accepted acquisition. Reset this state
 * on producer restart. Sequence separation must stay below half the uint32_t range.
 * All timestamps use the same extended microsecond clock.
 */
static inline bool lab_observe(LabInput *s, uint64_t now, bool available, uint32_t sequence,
                               uint64_t sample_us, uint32_t max_age_us)
{
    if (s->fresh && now >= s->expires_us)
        s->fresh = false;
    uint32_t delta = sequence - s->sequence;
    if (!available || (s->seen && (delta == 0 || delta >= UINT32_C(0x80000000))))
        return false;
    s->seen = true;
    s->sequence = sequence;
    if (sample_us > now || now - sample_us >= max_age_us)
        return false;
    s->expires_us = sample_us + max_age_us;
    s->fresh = true;
    return true;
}

typedef struct
{
    LabDeadline schedule;
    uint32_t period_us, bound_us;
} LabTask;

/**
 * Pick the oldest due step fitting strictly before both the timer and input expiry.
 * The reserve includes interrupt interference, dispatch overhead and guard time.
 * Ties follow table order. Return NULL if no step fits. Recheck after each step.
 */
static inline LabTask *lab_pick(LabTask *tasks, size_t count, const LabInput *input, uint64_t now,
                                uint64_t timer_us, uint32_t reserve_us)
{
    uint64_t limit = timer_us;
    if (input->fresh && input->expires_us < limit)
        limit = input->expires_us;
    if (now >= limit)
        return NULL;
    LabTask *best = NULL;
    for (size_t i = 0; i < count; ++i)
    {
        LabTask *task = &tasks[i];
        if (task->schedule.next_us > now || (uint64_t)task->bound_us + reserve_us >= limit - now)
            continue;
        if (!best || task->schedule.next_us < best->schedule.next_us)
            best = task;
    }
    return best;
}
