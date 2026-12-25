/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "scheduler.h"

#if defined(__riscv)
#define DISPATCH __attribute__((section(".ram_text")))
#else
#define DISPATCH
#endif

DISPATCH bool schedule_begin(Scheduler *s, uint32_t tick, uint32_t target, uint32_t now)
{
    uint32_t advance = tick - s->tick;
    if (!advance || advance > INT32_MAX)
        return false;
    s->skipped += advance - 1;
    s->tick = tick;
    s->target = target;
    s->started = now;
    return true;
}

DISPATCH void schedule_end(Scheduler *s, uint32_t now)
{
    uint32_t elapsed = now - s->target;
    if (elapsed > s->peak_us)
        s->peak_us = elapsed;
    if (elapsed >= TICK_US)
        ++s->overruns;
    s->busy_us += now - s->started;
    uint32_t ticks = s->tick - s->window;
    if (ticks >= LOAD_TICKS)
    {
        /* At 1 kHz mean busy microseconds per release equals permille. */
        s->load = s->busy_us / ticks;
        s->busy_us = 0;
        s->window = s->tick;
    }
}

DISPATCH void task_run(Scheduler *s, Task *task, uint32_t (*now)(void))
{
    uint32_t start = now();
    task->run();
    uint32_t cost = now() - start;
    ++task->stats.runs;
    if (cost > task->stats.peak_us)
        task->stats.peak_us = cost;
    if (cost > task->budget_us)
    {
        ++task->stats.violations;
        ++s->violations;
    }
}

DISPATCH void task_request(Background *job, uint32_t tick)
{
    if (!job->period && !job->pending)
    {
        job->due = tick;
        job->pending = true;
    }
}

static bool fits(const Background *job, uint32_t elapsed, uint32_t limit)
{
    return elapsed < limit && limit - elapsed > RESERVE_US &&
           job->task.budget_us < limit - elapsed - RESERVE_US;
}

/* Oldest fitting step first, ties in table order. Only execution consumes a
 * release. Check time again after selection before committing any changes. */
DISPATCH void schedule_background(Scheduler *s, Background *jobs, size_t count, uint32_t limit_us,
                                  uint32_t (*now)(void))
{
    if (limit_us > TICK_US)
        limit_us = TICK_US;
    uint32_t elapsed = now() - s->target;
    Background *best = NULL;
    for (size_t i = 0; i < count; ++i)
    {
        Background *job = &jobs[i];
        uint32_t age = s->tick - job->due;
        if ((!job->period && !job->pending) || age > INT32_MAX)
            continue;
        if (fits(job, elapsed, limit_us) && (!best || age > s->tick - best->due))
        {
            Background *old = best;
            best = job;
            job = old;
        }
        if (job)
        {
            ++job->deferred;
            ++s->deferred;
        }
    }
    if (!best)
        return;
    if (!fits(best, now() - s->target, limit_us))
    {
        ++best->deferred;
        ++s->deferred;
        return;
    }
    task_run(s, &best->task, now);
    if (best->period)
    {
        uint32_t missed = (s->tick - best->due) / best->period;
        best->merged += missed;
        s->merged += missed;
        best->due += (missed + 1U) * best->period;
    }
    else
        best->pending = false;
}
