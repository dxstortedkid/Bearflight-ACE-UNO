/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "observation.h"
#if LAB_BUDGET
#include "math_kernels.h"
static MathState computation;
static uint32_t math_peak, math_sum;
#endif

/* Fixture limits only. The sensor has a nominal 1 ms output interval. */
_Static_assert(LAB_ODR == 1000, "Recalculate stimulus and expiry intervals");
enum
{
    EXPIRE_US = 3000,
    QUIET_TICKS = 8000 / PERIOD_US,
    TEST_FAILED = 0x40000
};

typedef struct
{
    ObservationGate gate;
    Observation pending;
    MpuSample held;
    bool deferred, restart, stepped, replayed;
    uint32_t checks, reads, ready, masked, seeds, steps, repeats, late, expires, expired_at;
    uint32_t cuts, probes, max_age, min_dt, max_dt, min_gap, max_gap, last_step;
    uint32_t peak_delay, peak_finish, overruns, signature;
} FreshLab;
static FreshLab fresh;
static uint32_t fresh_error;

static void fresh_start(void)
{
#if LAB_BUDGET
    computation = (MathState){.q = {to_unit(encode(16384))}};
    math_peak = math_sum = 0;
#endif
    fresh =
        (FreshLab){.gate.last = (uint32_t)START_US, .min_dt = UINT32_MAX, .min_gap = UINT32_MAX};
    /* Discard status left over from console output before starting the timer. */
    MpuSample discard;
    if (!fresh_error)
        fresh_error = mpu_sample(gy91_exchange, &discard);
}

static void supervise(uint32_t now)
{
    uint32_t age = now - fresh.gate.last;
    if (fresh.gate.state == OBS_LIVE && age > fresh.max_age)
        fresh.max_age = age;
    if (observation_expire(&fresh.gate, now, EXPIRE_US))
    {
        fresh.expired_at = age;
        ++fresh.expires;
    }
}

static void offer(Observation job, const MpuSample *sample)
{
    uint32_t now = SCR1_TIMER->MTIME;
    supervise(now);
    uint32_t dt;
    switch (observation_offer(&fresh.gate, job, now, PERIOD_US, &dt))
    {
    case OBS_REPEAT:
        ++fresh.repeats;
        return;
    case OBS_LATE:
        ++fresh.late;
        return;
    case OBS_BLOCKED:
        fresh_error = TEST_FAILED;
        return;
    case OBS_SEED:
        fresh.stepped = false;
        ++fresh.seeds;
        return;
    case OBS_STEP:
        break;
    }
    uint32_t start = SCR1_TIMER->MTIME;
#if LAB_BUDGET
    /* A real observation releases one reproducible synthetic load. */
    uint32_t before = cycles();
    Stimulus input = stimulus(fresh.steps);
    if (!math_pipeline(&computation, &input))
        fresh_error = TEST_FAILED;
    uint32_t cost = cycles() - before;
    math_sum += cost;
    if (cost > math_peak)
        math_peak = cost;
#endif
    /* Observable virtual work, no gains, physical integration or outputs. */
    fresh.signature = (fresh.signature * 33U + dt) ^ (uint16_t)sample->gyro[2];
    ++fresh.steps;
    if (dt < fresh.min_dt)
        fresh.min_dt = dt;
    if (dt > fresh.max_dt)
        fresh.max_dt = dt;
    if (start - job.completed > fresh.peak_delay)
        fresh.peak_delay = start - job.completed;
    if (fresh.stepped)
    {
        uint32_t gap = start - fresh.last_step;
        if (gap < fresh.min_gap)
            fresh.min_gap = gap;
        if (gap > fresh.max_gap)
            fresh.max_gap = gap;
    }
    fresh.last_step = start;
    fresh.stepped = true;
}

static uint32_t short_exchange(uint8_t *bytes, unsigned count)
{
    return gy91_exchange_budget(bytes, count, 32U * CYCLES_PER_US);
}

static void fresh_poll(Trial trial, uint32_t tick, uint32_t target)
{
    if (fresh_error)
        return;
    if (fresh.restart)
    {
        /* Reserve one release for recovery. No samples during this release. */
        gy91_bus_init();
        uint8_t id = 0;
        fresh_error = mpu_probe(gy91_exchange, &id);
        if (!fresh_error)
        {
            ++fresh.probes;
            observation_reset(&fresh.gate, tick, SCR1_TIMER->MTIME);
        }
        fresh.restart = false;
        return;
    }
    if (fresh.deferred)
    {
        offer(fresh.pending, &fresh.held);
        fresh.deferred = false;
    }
    bool cut = trial == RECOVERY && tick == LAB_HZ;
    MpuSample sample;
    uint32_t error = mpu_sample(cut ? short_exchange : gy91_exchange, &sample);
    uint32_t end = SCR1_TIMER->MTIME;
    if (error || cut)
    {
        observation_fault(&fresh.gate, tick);
        if (cut && error == SPI_LAB_TIMEOUT)
        {
            ++fresh.cuts;
            fresh.restart = true;
        }
        else
            fresh_error = error ? error : TEST_FAILED;
        return;
    }
    ++fresh.reads;
    if (!sample.status)
        return;
    ++fresh.ready;
    if (trial == SILENCE && tick >= LAB_HZ - QUIET_TICKS / 2 && tick < LAB_HZ + QUIET_TICKS / 2)
    {
        ++fresh.masked;
        return;
    }
    Observation job = {.sequence = tick, .target = target, .completed = end};
    if (trial == RECOVERY && tick >= LAB_HZ / 2 && !fresh.pending.sequence)
    {
        fresh.pending = job;
        fresh.held = sample;
        fresh.deferred = true;
        return;
    }
    offer(job, &sample);
    if (trial == RECOVERY && tick >= LAB_HZ / 4 && !fresh.replayed)
    {
        fresh.replayed = true;
        offer(job, &sample);
    }
}

static void fresh_step(Trial trial, uint32_t tick, uint32_t target)
{
#if LAB_BUDGET
    trial = BASELINE;
#endif
    ++fresh.checks;
    supervise(SCR1_TIMER->MTIME);
    fresh_poll(trial, tick, target);
    supervise(SCR1_TIMER->MTIME);
    uint32_t finish = SCR1_TIMER->MTIME - target;
    if (finish > fresh.peak_finish)
        fresh.peak_finish = finish;
    if (finish >= PERIOD_US)
        ++fresh.overruns;
}

static void fresh_report(void)
{
#if LAB_BUDGET
    field("BUDGET source=", elbear_clock_read().source);
    field(" math_peak=", math_peak);
    field(" math_sum=", math_sum);
    field(" command=", (uint32_t)computation.command);
    field(" qz=", (uint32_t)computation.q[3]);
#else
    field("FRESH source=", elbear_clock_read().source);
#endif
    field(" odr=", LAB_ODR);
    field(" error=", fresh_error);
    field(" checks=", fresh.checks);
    field(" reads=", fresh.reads);
    field(" ready=", fresh.ready);
    field(" masked=", fresh.masked);
    field(" seeds=", fresh.seeds);
    field(" steps=", fresh.steps);
    field(" repeats=", fresh.repeats);
    field(" late=", fresh.late);
    field(" expires=", fresh.expires);
    field(" expired_at=", fresh.expired_at);
    field(" cuts=", fresh.cuts);
    field(" probes=", fresh.probes);
    field(" live=", fresh.gate.state == OBS_LIVE && fresh.stepped && !fresh.deferred);
    field(" age_us=", fresh.max_age);
    field(" dt_min=", fresh.min_dt);
    field(" dt_max=", fresh.max_dt);
    field(" gap_min=", fresh.min_gap);
    field(" gap_max=", fresh.max_gap);
    field(" delay_us=", fresh.peak_delay);
    field(" finish_us=", fresh.peak_finish);
    field(" overruns=", fresh.overruns);
    field(" signature=", fresh.signature);
}
