/* SPDX-License-Identifier: GPL-3.0-only */
#include "runtime/scheduler.h"
#include <assert.h>
#include <stdio.h>

static uint32_t clock_us, read_cost, calls, cost;

static uint32_t now(void)
{
    uint32_t stamp = clock_us;
    clock_us += read_cost;
    return stamp;
}

static void work(void)
{
    ++calls;
    clock_us += cost;
}

static void admission(void)
{
    Scheduler s = {.tick = 10, .target = UINT32_MAX - 100};
    Background jobs[] = {
        {.task = {.run = work, .budget_us = 100}, .period = 2, .due = 10},
        {.task = {.run = work, .budget_us = 200}},
    };
    task_request(&jobs[1], 6);
    task_request(&jobs[1], 9);
    assert(jobs[1].due == 6);
    clock_us = s.target + 200;
    /* The older event cannot fit before sensor expiry; the smaller step can. */
    schedule_background(&s, jobs, 2, 200 + RESERVE_US + 200, now);
    assert(calls == 1 && jobs[0].due == 12 && jobs[1].pending && jobs[1].deferred == 1);
    s.tick = 17;
    schedule_background(&s, jobs, 2, TICK_US, now);
    assert(calls == 2 && !jobs[1].pending && jobs[0].due == 12 && jobs[0].deferred == 1);
    /* Tie in age: table order. Periodic backlog runs once and preserves phase. */
    task_request(&jobs[1], 12);
    schedule_background(&s, jobs, 2, TICK_US, now);
    assert(calls == 3 && jobs[0].due == 18 && jobs[0].merged == 2 && s.merged == 2);
    assert(jobs[1].pending && s.deferred == 3);
    /* Time passes during selection, consuming the last microsecond of margin. */
    read_cost = 1;
    schedule_background(&s, jobs, 2, 201 + RESERVE_US + 200, now);
    read_cost = 0;
    assert(calls == 3 && jobs[1].pending && s.deferred == 4);
    jobs[1].task.budget_us = UINT32_MAX;
    schedule_background(&s, jobs, 2, UINT32_MAX, now);
    assert(calls == 3 && s.deferred == 5);
    jobs[1].task.budget_us = 200;
    clock_us = s.target + TICK_US;
    schedule_background(&s, jobs, 2, UINT32_MAX, now);
    assert(calls == 3 && s.deferred == 6);
}

static void overload(void)
{
    Scheduler s = {.tick = UINT32_MAX - 1, .window = UINT32_MAX - 1};
    Task mandatory = {.run = work, .budget_us = 300};
    Background bg = {.task = {.run = work, .budget_us = 10}, .period = 1, .due = UINT32_MAX};
    clock_us = UINT32_MAX - 500;
    assert(schedule_begin(&s, 1, clock_us, clock_us));
    assert(s.skipped == 2);
    assert(!schedule_begin(&s, 1, 0, 0) && !schedule_begin(&s, 0, 0, 0));
    cost = TICK_US;
    task_run(&s, &mandatory, now);
    schedule_background(&s, &bg, 1, TICK_US, now);
    schedule_end(&s, now());
    assert(s.overruns == 1 && s.peak_us == TICK_US && s.violations == 1);
    assert(mandatory.stats.violations == 1 && mandatory.stats.peak_us == TICK_US);
    assert(bg.deferred == 1 && !bg.task.stats.runs);
    assert(schedule_begin(&s, 2, clock_us, clock_us));
    cost = 10;
    schedule_background(&s, &bg, 1, TICK_US, now);
    assert(bg.task.stats.runs == 1 && !bg.task.stats.violations && bg.due == 3 && bg.merged == 3);
}

int main(void)
{
    admission();
    overload();
    Scheduler s = {0};
    Task foreground = {.run = work, .budget_us = 800};
    Background job = {.task = {.run = work, .budget_us = 100}, .period = 5, .due = 5};
    for (uint32_t i = 1; i <= 100000; ++i)
    {
        uint32_t target = i * TICK_US - 1000000U;
        clock_us = target + 10;
        assert(schedule_begin(&s, i, target, clock_us));
        cost = i % 5 == 0 ? 800 : 200;
        task_run(&s, &foreground, now);
        cost = 100;
        schedule_background(&s, &job, 1, TICK_US, now);
        schedule_end(&s, now());
        if (i % LOAD_TICKS == 0)
            assert(s.load == (i == LOAD_TICKS ? 339U : 340U));
    }
    assert(s.peak_us == 810 && !s.skipped && !s.overruns && !s.violations && !s.merged);
    assert(job.task.stats.runs == 19999 && job.deferred == 20000 && job.due == 100000);
    puts("PASS: aging, guard, rollover, overload, coalescing and 100000 releases");
}
