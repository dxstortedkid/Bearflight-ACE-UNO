/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "compiler.h"
#include <stdint.h>

typedef struct
{
    uint32_t samples, previous_start;
    uint32_t min_period, max_period;
    uint32_t min_work, max_work, late;
    uint64_t total_work;
} TickProfile;

/* All times are in microseconds. Exclude the wait for the next tick. */
FORCE_INLINE void profile_record(TickProfile *p, uint32_t start, uint32_t end, uint32_t deadline)
{
    uint32_t work = end - start;
    if (p->samples)
    {
        uint32_t period = start - p->previous_start;
        if (p->samples == 1 || period < p->min_period)
            p->min_period = period;
        if (period > p->max_period)
            p->max_period = period;
    }
    if (!p->samples || work < p->min_work)
        p->min_work = work;
    if (work > p->max_work)
        p->max_work = work;
    if ((int32_t)(end - deadline) > 0)
        ++p->late;
    p->previous_start = start;
    p->total_work += work;
    ++p->samples;
}
