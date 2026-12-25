/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Foreground only. All times are in microseconds on the same wrapping clock.
 * Service and sequence differences must remain below half the counter range. */
typedef struct
{
    uint32_t sequence, target, completed;
} Observation;

typedef enum
{
    OBS_WAIT,
    OBS_LIVE,
    OBS_EXPIRED,
    OBS_FAULT
} ObservationState;

typedef struct
{
    ObservationState state;
    uint32_t last, sequence;
    bool seen;
} ObservationGate;

typedef enum
{
    OBS_REPEAT,
    OBS_LATE,
    OBS_BLOCKED,
    OBS_SEED,
    OBS_STEP
} ObservationResult;

static inline bool observation_expire(ObservationGate *g, uint32_t now, uint32_t limit)
{
    if ((g->state == OBS_WAIT || g->state == OBS_LIVE) && now - g->last >= limit)
    {
        g->state = OBS_EXPIRED;
        return true;
    }
    return false;
}

static inline void observation_fault(ObservationGate *g, uint32_t sequence)
{
    g->state = OBS_FAULT;
    g->seen = true;
    g->sequence = sequence;
}

/* Call only after a successful transport check. Discard all earlier jobs. */
static inline void observation_reset(ObservationGate *g, uint32_t sequence, uint32_t now)
{
    *g = (ObservationGate){.seen = true, .sequence = sequence, .last = now};
}

/* Service expiry before offering a result, including after blocking I/O.
 * A sequence identifies a read job. Equal physical values can be fresh. */
static inline ObservationResult observation_offer(ObservationGate *g, Observation o, uint32_t now,
                                                  uint32_t period, uint32_t *dt)
{
    *dt = 0;
    if (g->state == OBS_FAULT)
        return OBS_BLOCKED;
    uint32_t advance = o.sequence - g->sequence;
    if (g->seen && (!advance || advance > INT32_MAX))
        return OBS_REPEAT;
    g->seen = true;
    g->sequence = o.sequence;
    uint32_t elapsed = now - o.target;
    if (elapsed >= period || o.completed - o.target > elapsed)
        return OBS_LATE;
    if (g->state == OBS_LIVE)
    {
        uint32_t delta = o.completed - g->last;
        if (!delta || delta > INT32_MAX)
            return OBS_REPEAT;
        *dt = delta;
    }
    g->last = o.completed;
    g->state = OBS_LIVE;
    return *dt ? OBS_STEP : OBS_SEED;
}
