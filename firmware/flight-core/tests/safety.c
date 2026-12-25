/* SPDX-License-Identifier: GPL-3.0-only */
#include "runtime/scheduler.h"
#include "safety/supervisor.h"
#include "sensors/imu.h"
#include <assert.h>
#include <stdio.h>

static SafetyInput healthy(void)
{
    return (SafetyInput){.imu_valid = true,
                         .calibrated = true,
                         .receiver_valid = true,
                         .output_enabled = true,
                         .throttle_low = true};
}

static void advance(Safety *s, SafetyInput *in)
{
    ++in->tick;
    in->target += TICK_US;
    in->sample_time = in->target + 200;
    in->now = in->target + 400;
    safety_update(s, in);
}

static void step(Safety *s, SafetyInput *in, SafetyState state)
{
    advance(s, in);
    assert(s->state == state);
    assert(safety_permit(s, in, s->generation) == (state == SAFE_ARMED));
    assert(safety_finish(s, in->tick, 0));
    assert(!safety_permit(s, in, s->generation));
}

static void recovery(void)
{
    Safety s = {0};
    SafetyInput in = healthy();
    assert(s.state == SAFE_BOOT && !safety_permit(&s, &in, 0));
    in.arm = true;
    in.imu_valid = false;
    step(&s, &in, SAFE_CHECK);
    in.imu_valid = true;
    step(&s, &in, SAFE_INHIBITED);
    in.arm = false;
    step(&s, &in, SAFE_READY);
    in.arm = true;
    step(&s, &in, SAFE_ARMED);
    uint32_t first = s.generation;
    in.throttle_low = false;
    step(&s, &in, SAFE_ARMED);
    in.receiver_valid = false;
    in.faults = FAULT_STALE | FAULT_BUS;
    step(&s, &in, SAFE_FAILSAFE);
    uint32_t simultaneous = FAULT_STALE | FAULT_BUS | FAULT_PERMISSION;
    assert(s.active == simultaneous && s.latched == simultaneous && s.history == simultaneous);
    assert(s.generation != first);
    in.arm = false;
    in.acknowledge = true;
    step(&s, &in, SAFE_FAILSAFE);
    in.faults = 0;
    in.receiver_valid = true;
    in.throttle_low = true;
    step(&s, &in, SAFE_FAILSAFE);
    assert(!s.active && s.latched == simultaneous);
    in.acknowledge = false;
    step(&s, &in, SAFE_FAILSAFE);
    in.acknowledge = true;
    step(&s, &in, SAFE_INHIBITED);
    assert(!s.latched && s.history == simultaneous);
    in.acknowledge = false;
    in.arm = true;
    step(&s, &in, SAFE_INHIBITED);
    in.arm = false;
    step(&s, &in, SAFE_READY);
    in.arm = true;
    advance(&s, &in);
    assert(!safety_permit(&s, &in, first) && safety_permit(&s, &in, s.generation));
    assert(safety_finish(&s, in.tick, 0));
    in.arm = false;
    step(&s, &in, SAFE_READY);
    in.faults = FAULT_SAMPLE;
    step(&s, &in, SAFE_FAULT);
    in.faults = 0;
    step(&s, &in, SAFE_FAULT);
    assert(!s.active && s.latched == FAULT_SAMPLE && s.history == (simultaneous | FAULT_SAMPLE));
}

static void permission(void)
{
    Safety s = {.tick = UINT32_MAX - 1};
    SafetyInput in = healthy();
    in.tick = s.tick;
    in.target = UINT32_MAX - 2200;
    step(&s, &in, SAFE_READY);
    in.arm = true;
    advance(&s, &in);
    assert(in.tick == 0 && s.state == SAFE_ARMED && !s.active);
    assert(safety_permit(&s, &in, s.generation));
    for (unsigned bits = 0; bits < 256; ++bits)
    {
        SafetyInput current = in;
        current.calibrated = !(bits & 1);
        current.receiver_valid = !(bits & 2);
        current.imu_valid = !(bits & 4);
        current.output_enabled = !(bits & 8);
        current.arm = !(bits & 16);
        if (bits & 32)
            current.sample_time = current.now - STALE_US;
        if (bits & 64)
            current.now = current.target + TICK_US;
        if (bits & 128)
            current.faults = FAULT_BUS;
        assert(safety_permit(&s, &current, s.generation) == (bits == 0));
    }
    in.tick++;
    assert(!safety_permit(&s, &in, s.generation));
    assert(!safety_finish(&s, s.tick, FAULT_DEADLINE | FAULT_BUDGET));
    assert(s.state == SAFE_FAILSAFE && s.progress == 1);
    assert(!safety_finish(&s, s.tick, 0) && (s.latched & FAULT_PROGRESS));
}

static void bench_lockout(void)
{
    Safety s = {0};
    SafetyInput in = {.target = UINT32_MAX - 100000};
    for (unsigned tick = 1; tick <= 100000; ++tick)
    {
        /* Missing flight prerequisites must dominate any request pattern. */
        in.arm = tick & 1;
        in.acknowledge = tick & 2;
        in.imu_valid = tick > 244 && tick != 1500 && tick != 2500;
        in.faults = tick == 1500 ? FAULT_STALE : (tick == 2500 ? FAULT_BUS : 0);
        advance(&s, &in);
        uint32_t history = (tick >= 1500 ? FAULT_STALE : 0) | (tick >= 2500 ? FAULT_BUS : 0);
        assert(s.blocks == (in.imu_valid ? 14U : 15U));
        assert(s.active == in.faults && s.latched == history && s.history == history);
        assert(s.state == (history ? SAFE_FAULT : (in.imu_valid ? SAFE_INHIBITED : SAFE_CHECK)));
        assert(!safety_permit(&s, &in, s.generation));
        assert(safety_finish(&s, tick, 0) && s.progress == tick);
    }
}

int main(void)
{
    recovery();
    permission();
    bench_lockout();
    for (unsigned bits = 0; bits < 32; ++bits)
    {
        Safety s = {0};
        SafetyInput in = {.imu_valid = bits & 1,
                          .receiver_valid = bits & 2,
                          .calibrated = bits & 4,
                          .output_enabled = bits & 8,
                          .throttle_low = bits & 16};
        advance(&s, &in);
        assert((s.state == SAFE_READY) == (bits == 31));
        assert(safety_finish(&s, in.tick, 0));
        in.arm = true;
        advance(&s, &in);
        assert(safety_permit(&s, &in, s.generation) == (bits == 31));
    }
    Safety s = {0};
    SafetyInput in = healthy();
    advance(&s, &in);
    ++in.tick; /* Omit completion and skip one publication. */
    advance(&s, &in);
    assert(s.active == (FAULT_SKIP | FAULT_PROGRESS) && s.state == SAFE_FAULT);
    assert(!safety_finish(&s, in.tick, 0) && !s.progress);
    assert(!safety_finish(&s, in.tick, 0) && !s.progress);
    advance(&s, &in);
    assert(!safety_finish(&s, in.tick + 1, 0) && !s.progress);
    puts("PASS: preflight, 256 publication checks, simultaneous faults, recovery and progress");
}
