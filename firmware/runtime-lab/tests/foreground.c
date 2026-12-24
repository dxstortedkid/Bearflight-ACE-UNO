/* SPDX-License-Identifier: GPL-3.0-only */
#include "foreground.h"
#include <assert.h>
#include <stdio.h>

static void boundaries(void)
{
    LabInput input = {0};
    assert(!lab_observe(&input, 100, false, 0, 0, 20));
    assert(!input.fresh);
    assert(lab_observe(&input, 100, true, UINT32_MAX, 99, 20));
    assert(!lab_observe(&input, 101, true, UINT32_MAX, 101, 20));
    assert(input.expires_us == 119);
    assert(lab_observe(&input, 102, true, 0, 102, 20));
    assert(!lab_observe(&input, 103, true, UINT32_MAX, 103, 20));
    assert(!lab_observe(&input, 104, true, 1, 120, 20));
    assert(input.expires_us == 122);
    LabTask tasks[] = {{{.next_us = 100}, 100, 8}, {{.next_us = 101}, 100, 7}};
    /* Equality is a rejection. The younger job still fits. */
    assert(lab_pick(tasks, 2, &input, 110, 200, 4) == &tasks[1]);
    assert(lab_pick(tasks, 2, &input, 110, 121, 4) == NULL);
    assert(lab_pick(tasks, 2, &input, 110, 110, 0) == NULL);
    assert(lab_pick(tasks, 2, &input, 110, 109, 0) == NULL);
    assert(lab_pick(tasks, 2, &input, 110, 200, UINT32_MAX) == NULL);
    assert(!lab_observe(&input, 122, false, 0, 0, 20));
    assert(!input.fresh);
    assert(!lab_observe(&input, 122, true, 1, 120, 20));
    assert(!lab_observe(&input, 122, true, 2, 102, 20));
    assert(!lab_observe(&input, 122 + (UINT64_C(1) << 32), false, 0, 0, 20));
    assert(!input.fresh);
}

typedef enum
{
    UNGUARDED,
    GUARDED,
    SPLIT
} Policy;

/* Virtual time only. SPLIT alternates two halves of B across consecutive periods. */
static void run(unsigned hz, Policy policy)
{
    const unsigned period = 1000000U / hz;
    const uint64_t start = (UINT64_C(1) << 32) - 250U * period;
    uint64_t now = start;
    LabDeadline timer = {.next_us = start};
    LabTask tasks[] = {{{.next_us = start}, period, 300}, {{.next_us = start}, 2 * period, 450}};
    if (policy == SPLIT)
    {
        tasks[1].period_us /= 2;
        tasks[1].bound_us /= 2;
    }
    LabInput input = {0};
    unsigned updates = 0, expired = 0, misses = 0, max_late = 0;
    unsigned runs[2] = {0}, skipped[2] = {0}, max_wait[2] = {0};
    for (unsigned tick = 0; tick < 1000; ++tick)
    {
        uint64_t release = start + (uint64_t)tick * period;
        if (now < release)
            now = release;
        assert(lab_release(&timer, now, period) == 1);
        /* Missing updates span the low-word wrap. One delayed frame arrives in the gap. */
        bool new_data = tick < 200 || tick >= 400;
        uint64_t sample = tick == 300 ? release - 4U * period : release;
        bool was_fresh = input.fresh;
        bool accepted =
            lab_observe(&input, now, new_data || tick == 300, tick, sample, 3U * period);
        assert(accepted == new_data);
        updates += accepted;
        if (was_fresh && !input.fresh)
        {
            assert(tick == 202);
            ++expired;
        }
        assert(input.fresh == (tick < 202 || tick >= 400));
        now += 200; /* Fixed synthetic foreground work, including during silence. */
        for (;;)
        {
            LabTask *task = NULL;
            if (policy != UNGUARDED)
                task = lab_pick(tasks, 2, &input, now, timer.next_us, 60 + 40);
            else
            {
                for (unsigned i = 0; i < 2; ++i)
                    if (tasks[i].schedule.next_us <= release)
                    {
                        task = &tasks[i];
                        break;
                    }
            }
            if (!task)
                break;
            size_t i = task - tasks;
            ++runs[i];
            unsigned wait = (unsigned)(now - task->schedule.next_us);
            if (wait > max_wait[i])
                max_wait[i] = wait;
            uint32_t due = lab_release(&task->schedule, now, task->period_us);
            assert(due);
            skipped[i] += due - 1;
            now += task->bound_us + 60; /* Injected interrupt interference per step. */
        }
        if (now > timer.next_us)
        {
            unsigned late = (unsigned)(now - timer.next_us);
            ++misses;
            if (late > max_late)
                max_late = late;
        }
    }
    assert(timer.elapsed == 1000 && updates == 800 && expired == 1);
    assert(misses == (policy == UNGUARDED && hz == 1000 ? 500U : 0U));
    assert(max_late == (misses ? 70U : 0U));
    bool overloaded = policy == GUARDED && hz == 1000;
    assert(runs[0] == (overloaded ? 500U : 1000U));
    assert(runs[1] == (policy == SPLIT ? 1000U : 500U));
    assert(runs[1] * tasks[1].bound_us == 500U * 450U);
    assert(skipped[0] == (overloaded ? 499U : 0U) && !skipped[1]);
    unsigned pending = tasks[0].schedule.next_us < timer.next_us;
    assert(runs[0] + skipped[0] + pending == 1000);
    printf("%u Hz policy=%u misses=%u worst_us=%u A=%u B_steps=%u skipped_A=%u pending_A=%u "
           "wait_us=%u/%u updates=%u expiry=%u\n",
           hz, (unsigned)policy, misses, max_late, runs[0], runs[1], skipped[0], pending,
           max_wait[0], max_wait[1], updates, expired);
}

int main(void)
{
    boundaries();
    for (unsigned hz = 500; hz <= 1000; hz *= 2)
    {
        run(hz, UNGUARDED);
        run(hz, GUARDED);
        run(hz, SPLIT);
    }
}
