/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

typedef struct
{
    uint64_t next_us;
    uint32_t elapsed;
} LabDeadline;

/**
 * Advance an absolute schedule; return the number of releases due, including the latest.
 * The lab window is two seconds, with a nonzero period and lateness below 2^32 us.
 * An early or repeated IRQ leaves the schedule unchanged.
 */
static inline uint32_t lab_release(LabDeadline *d, uint64_t now_us, uint32_t period_us)
{
    if (now_us < d->next_us)
        return 0;
    uint32_t late = (uint32_t)(now_us - d->next_us);
    uint32_t due = 1U + late / period_us;
    d->next_us += (uint64_t)due * period_us;
    d->elapsed += due;
    return due;
}

/** Consume only the latest release. Return zero if no new work is available. */
static inline uint32_t lab_consume(uint32_t *seen, uint32_t published)
{
    uint32_t count = published - *seen;
    *seen = published;
    return count;
}
