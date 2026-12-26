/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "app.h"
#include "sensors/imu.h"

/* Snapshot once, then emit at most one byte per release. A stalled TX port
 * can lose reports but cannot delay acquisition or tear a snapshot. */
typedef struct
{
    const char *cursor;
    uint32_t values[45], drops;
    unsigned field, remaining;
    char digits[11];
} Report;

static inline void snapshot(Report *r, const Imu *imu, const Runtime *app, uint32_t test)
{
    const Scheduler *s = &app->schedule;
    if (r->cursor)
    {
        ++r->drops;
        return;
    }
    /* # is unsigned decimal, % is signed decimal. */
    *r = (Report){.cursor =
                      "CORE test=# tick=# phase=# gate=# valid=# config=# reads=# seeds=# steps=# "
                      "expired=# faults=# last=# rejected=# skip=# over=# peak_us=# drops=# dt=# "
                      "load=# checks=# health=# poll=# filter=# snap=# tx=# defer=# merge=# "
                      "budget=# safe=# state=# block=# active=# latch=# hist=# grants=# done=# "
                      "ax=% ay=% az=% gx=% gy=% gz=% fx=% fy=% fz=%\r\n",
                  .drops = r->drops,
                  .values = {test,
                             s->tick,
                             imu->phase,
                             imu->gate.state,
                             imu_valid(imu),
                             imu->configured,
                             imu->reads,
                             imu->seeds,
                             imu->steps,
                             imu->expired,
                             imu->faults,
                             imu->last_error,
                             imu->rejected,
                             s->skipped,
                             s->overruns,
                             s->peak_us,
                             r->drops,
                             imu->dt,
                             s->load,
                             app->health.stats.runs,
                             app->health.stats.peak_us,
                             app->poll.stats.peak_us,
                             app->filter.stats.peak_us,
                             app->background[SNAPSHOT].task.stats.peak_us,
                             app->background[TRANSMIT].task.stats.peak_us,
                             s->deferred,
                             s->merged,
                             s->violations,
                             app->supervise.stats.peak_us,
                             app->safety.state,
                             app->safety.blocks,
                             app->safety.active,
                             app->safety.latched,
                             app->safety.history,
                             app->safety.grants,
                             app->safety.progress,
                             imu->sample.accel[0],
                             imu->sample.accel[1],
                             imu->sample.accel[2],
                             imu->sample.gyro[0],
                             imu->sample.gyro[1],
                             imu->sample.gyro[2],
                             imu->filtered[0] / GYRO_SCALE,
                             imu->filtered[1] / GYRO_SCALE,
                             imu->filtered[2] / GYRO_SCALE}};
}

static inline char report_next(Report *r)
{
    if (r->remaining)
        return r->digits[--r->remaining];
    char c = *r->cursor++;
    if (!*r->cursor)
        r->cursor = 0;
    if (c != '#' && c != '%')
        return c;
    uint32_t value = r->values[r->field++];
    bool negative = c == '%' && value > INT32_MAX;
    if (negative)
        value = 0U - value;
    do
    {
        r->digits[r->remaining++] = (char)('0' + value % 10U);
        value /= 10U;
    } while (value);
    if (negative)
        return '-';
    return r->digits[--r->remaining];
}
