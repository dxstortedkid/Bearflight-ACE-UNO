/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "supervisor.h"
#include "platform/placement.h"
#include "runtime/scheduler.h"
#include "sensors/imu.h"

RAM_CODE static uint32_t blocks(const SafetyInput *in)
{
    uint32_t mask = 0;
    if (!in->imu_valid || in->now - in->sample_time >= STALE_US)
        mask |= BLOCK_IMU;
    if (!in->calibrated)
        mask |= BLOCK_CALIBRATION;
    if (!in->receiver_valid)
        mask |= BLOCK_RECEIVER;
    else if (!in->throttle_low)
        mask |= BLOCK_THROTTLE;
    if (!in->output_enabled)
        mask |= BLOCK_OUTPUT;
    return mask;
}

RAM_CODE static void transition(Safety *s, SafetyState next)
{
    if ((s->state == SAFE_ARMED) != (next == SAFE_ARMED))
        ++s->generation;
    s->state = next;
}

RAM_CODE static void latch(Safety *s, uint32_t faults)
{
    s->active |= faults;
    s->latched |= faults;
    s->history |= faults;
    bool running = s->state == SAFE_ARMED || s->state == SAFE_FAILSAFE;
    transition(s, running ? SAFE_FAILSAFE : SAFE_FAULT);
}

RAM_CODE void safety_update(Safety *s, const SafetyInput *in)
{
    uint32_t faults = in->faults;
    if (in->tick - s->tick != 1)
        faults |= FAULT_SKIP;
    if (s->evaluated)
        faults |= FAULT_PROGRESS;
    if (in->now - in->target >= TICK_US)
        faults |= FAULT_DEADLINE;
    bool ack = in->acknowledge && !s->previous_ack;
    s->previous_ack = in->acknowledge;
    s->tick = in->tick;
    s->evaluated = true;
    s->active = 0;
    s->blocks = blocks(in);
    if ((s->state == SAFE_ARMED || s->state == SAFE_FAILSAFE) && (s->blocks & ~BLOCK_THROTTLE))
        faults |= FAULT_PERMISSION;
    if (faults)
    {
        latch(s, faults);
        return;
    }
    if (s->latched)
    {
        /* Recovery consumes a separate acknowledgement after the fault clears.
         * A held switch or an acknowledgement during a fault cannot rearm. */
        if (ack && !in->arm && !s->blocks)
        {
            s->latched = 0;
            transition(s, SAFE_INHIBITED);
        }
        return;
    }
    if (s->state == SAFE_ARMED && in->arm)
        return;
    if (s->blocks & BLOCK_IMU)
        transition(s, SAFE_CHECK);
    else if (s->blocks || in->acknowledge)
        transition(s, SAFE_INHIBITED);
    else if (!in->arm)
        transition(s, SAFE_READY);
    else if (s->state == SAFE_READY)
        transition(s, SAFE_ARMED);
    else
        transition(s, SAFE_INHIBITED);
}

RAM_CODE bool safety_permit(const Safety *s, const SafetyInput *in, uint32_t generation)
{
    /* A state value alone cannot authorize a command. Recheck age, current
     * request, dispatch ownership and the generation carried by the producer. */
    return s->evaluated && s->state == SAFE_ARMED && !s->active && !s->latched &&
           generation == s->generation && in->tick == s->tick && in->arm && !in->faults &&
           in->now - in->target < TICK_US && !(blocks(in) & ~BLOCK_THROTTLE);
}

RAM_CODE bool safety_finish(Safety *s, uint32_t tick, uint32_t faults)
{
    if (!s->evaluated || tick != s->tick)
        faults |= FAULT_PROGRESS;
    s->evaluated = false;
    if (faults)
        latch(s, faults);
    if (s->active & (FAULT_SKIP | FAULT_DEADLINE | FAULT_BUDGET | FAULT_PROGRESS))
        return false;
    ++s->progress;
    return true;
}
