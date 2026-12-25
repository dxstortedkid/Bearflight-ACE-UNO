/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "imu.h"

typedef struct
{
    uint32_t skipped, overruns, peak_us, drops;
} Timing;

/* Snapshot once, then emit at most one byte per release. A stalled TX port
 * can lose reports but cannot delay acquisition or tear a snapshot. */
typedef struct
{
    const char *cursor;
    uint32_t values[27];
    unsigned field, remaining;
    char digits[11];
} Report;

static inline void snapshot(Report *r, const Imu *imu, Timing *timing, uint32_t tick, bool test)
{
    if (r->cursor)
    {
        ++timing->drops;
        return;
    }
    /* # is unsigned decimal, % is signed decimal. */
    *r = (Report){.cursor =
                      "CORE test=# tick=# phase=# gate=# valid=# config=# reads=# seeds=# steps=# "
                      "expired=# faults=# last=# rejected=# skip=# over=# peak_us=# drops=# dt=# "
                      "ax=% ay=% az=% gx=% gy=% gz=% fx=% fy=% fz=%\r\n",
                  .values = {test,
                             tick,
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
                             timing->skipped,
                             timing->overruns,
                             timing->peak_us,
                             timing->drops,
                             imu->dt,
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
