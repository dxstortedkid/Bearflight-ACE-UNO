/* SPDX-License-Identifier: GPL-3.0-only */
#include "observation.h"
#include <assert.h>
#include <stdio.h>

static void boundaries(void)
{
    uint32_t dt = 123;
    ObservationGate g = {.last = UINT32_MAX - 1000};
    assert(!observation_expire(&g, 1998, 3000));
    assert(observation_expire(&g, 1999, 3000));
    assert(!observation_expire(&g, 2000, 3000));
    Observation first = {UINT32_MAX, 2000, 2200};
    assert(observation_offer(&g, first, 2200, 500, &dt) == OBS_SEED && dt == 0);
    assert(observation_offer(&g, first, 2300, 500, &dt) == OBS_REPEAT && dt == 0);
    Observation second = {0, 2500, 2700};
    assert(observation_offer(&g, second, 2999, 500, &dt) == OBS_STEP && dt == 500);
    assert(observation_offer(&g, first, 3000, 500, &dt) == OBS_REPEAT && dt == 0);
    Observation delayed = {1, 3000, 3200};
    assert(observation_offer(&g, delayed, 3500, 500, &dt) == OBS_LATE && dt == 0);
    assert(observation_offer(&g, delayed, 3501, 500, &dt) == OBS_REPEAT);
    Observation future = {2, 3500, 3750};
    assert(observation_offer(&g, future, 3749, 500, &dt) == OBS_LATE);
    assert(g.last == 2700 && observation_expire(&g, 5700, 3000));
    Observation after = {7, 6000, 6200};
    assert(observation_offer(&g, after, 6200, 500, &dt) == OBS_SEED && dt == 0);
    observation_fault(&g, 8);
    Observation blocked = {9, 7000, 7200};
    assert(observation_offer(&g, blocked, 7200, 500, &dt) == OBS_BLOCKED && dt == 0);
    assert(!observation_expire(&g, 12000, 3000) && g.state == OBS_FAULT);
    observation_reset(&g, 18, 12000);
    assert(observation_offer(&g, blocked, 12000, 500, &dt) == OBS_REPEAT);
    Observation recovered = {19, 12500, 12700};
    assert(observation_offer(&g, recovered, 12700, 500, &dt) == OBS_SEED && dt == 0);
}

/* Compare modular timestamps with a monotonic reference. Each observation
 * has the same payload. Only the job sequence and timing distinguish them. */
static void stream(uint32_t period)
{
    uint64_t start = UINT32_MAX - 10000U, last = start;
    bool live = false, expired = false;
    ObservationGate g = {.last = (uint32_t)start};
    for (unsigned i = 1; i <= 100000; ++i)
    {
        uint64_t target = start + i * period;
        uint64_t done = target + 180 + i % 23;
        uint32_t dt;
        bool due = !expired && done - last >= 3000;
        assert(observation_expire(&g, (uint32_t)done, 3000) == due);
        if (due)
        {
            expired = true;
            live = false;
        }
        if (i % 41 < 10 || i % 3 == 0)
            continue;
        Observation job = {i - 50U, (uint32_t)target, (uint32_t)done};
        ObservationResult result = observation_offer(&g, job, (uint32_t)done, period, &dt);
        assert(result == (live ? OBS_STEP : OBS_SEED));
        assert(dt == (live ? done - last : 0));
        assert(observation_offer(&g, job, (uint32_t)done, period, &dt) == OBS_REPEAT && !dt);
        live = true;
        expired = false;
        last = done;
    }
}

int main(void)
{
    boundaries();
    stream(500);
    stream(1000);
    puts("PASS: 200000 releases, expiry, wrap, replay, delayed jobs and fault recovery");
}
