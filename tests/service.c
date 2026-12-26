/* SPDX-License-Identifier: GPL-3.0-only */
#include "diagnostics/status.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static Imu imu;
static uint8_t regs[128];
static uint32_t clock_us, sequence, target, calls, starts, writes, failure;
static bool corrupt;

static void start(void)
{
    ++starts;
}

static uint32_t now(void)
{
    return clock_us;
}

static uint32_t exchange(uint8_t *frame, unsigned count)
{
    ++calls;
    clock_us += 200;
    if (failure)
        return failure;
    uint8_t reg = frame[0] & 127;
    if (frame[0] & 128)
    {
        assert(reg + count - 1 <= sizeof regs);
        memcpy(frame + 1, regs + reg, count - 1);
        if (corrupt && reg == 0x1b)
            frame[1] ^= 1;
    }
    else
    {
        assert(count == 2 && regs[MPU_WHO_AM_I] == MPU_ID);
        regs[reg] = frame[1];
        ++writes;
    }
    return 0;
}

static void step(uint32_t delay)
{
    const ImuPort port = {start, exchange, now};
    target += TICK_US;
    clock_us = target + delay;
    calls = 0;
    imu_supervise(&imu, now());
    if (imu_poll(&imu, &port, ++sequence, target, TICK_US))
        imu_filter(&imu);
    assert(calls <= 1);
}

static void configure(void)
{
    uint32_t before = imu.configured;
    for (unsigned i = 0; i < 400 && imu.phase != IMU_STREAM; ++i)
    {
        assert(!imu_valid(&imu));
        step(0);
    }
    assert(imu.configured == before + 1 && imu.gate.state == OBS_WAIT);
    assert(regs[0x1b] == 0 && regs[0x1a] == 2 && regs[0x19] == 0 && regs[0x6a] == 16);
}

static void test_status(void)
{
    Report r = {0};
    Runtime app = {.schedule = {.peak_us = 432, .skipped = UINT32_MAX, .tick = UINT32_MAX}};
    snapshot(&r, &imu, &app, false);
    snapshot(&r, &imu, &app, true);
    assert(r.drops == 1);
    char line[500];
    unsigned n = 0;
    while (r.cursor)
    {
        assert(n < sizeof line - 1);
        line[n++] = report_next(&r);
    }
    line[n] = 0;
    assert(r.field == sizeof r.values / sizeof r.values[0]);
    assert(strstr(line, "CORE test=0 tick=4294967295 ") == line);
    assert(strstr(line, "skip=4294967295 over=0 peak_us=432 drops=0 "));
    assert(strstr(line, "gx=-32768 gy=32767 gz=-1 fx=-32768 fy=32767 fz=-1\r\n"));
}

static void test_health_only(void)
{
    Imu idle = imu;
    idle.gate.last = UINT32_MAX - 900;
    imu_supervise(&idle, idle.gate.last + STALE_US - 1);
    assert(imu_valid(&idle));
    imu_supervise(&idle, idle.gate.last + STALE_US);
    imu_supervise(&idle, idle.gate.last + STALE_US + TICK_US);
    assert(!imu_valid(&idle) && idle.expired == 1 && !idle.sample.status);
    assert(idle.reads == imu.reads && idle.steps == imu.steps);
}

int main(void)
{
#if CORE_CONFIG
    imu.settings = settings_defaults();
#endif
    target = UINT32_MAX - 100000;
    sequence = UINT32_MAX - 20;
    imu.due = target;
    step(0);
    step(0);
    assert(!writes && imu.last_error == MPU_ID_ERROR && starts == 1);
    regs[MPU_WHO_AM_I] = MPU_ID;
    corrupt = true;
    for (unsigned i = 0; i < 249; ++i)
    {
        step(0);
        assert(!calls && starts == 1);
    }
    for (unsigned i = 0; i < 100 && imu.faults == 1; ++i)
        step(0);
    assert(imu.faults == 2 && imu.last_error == (MPU_CONFIG_ERROR | 0x1b));
    corrupt = false;
    configure();
    regs[0x3a] = 1;
    const uint8_t axes[] = {0x80, 0, 0x7f, 0xff, 0xff, 0xff};
    memcpy(regs + 0x43, axes, sizeof axes);
    step(0);
    assert(!imu_valid(&imu) && imu.seeds == 1);
    step(0);
    assert(imu_valid(&imu) && imu.steps == 1 && imu.dt == 1000);
    test_status();
    test_health_only();
    regs[0x43] = 0x7f;
    regs[0x44] = 0xff;
    step(800);
    assert(imu.rejected == 1 && imu.steps == 1 && imu.filtered[0] == -32768 * GYRO_SCALE);
    step(0);
    assert(imu.dt == 2000 && imu.filtered[0] == -GYRO_SCALE / 2);
    regs[0x3a] = 0;
    for (unsigned i = 0; i < 3; ++i)
        step(0);
    assert(imu.expired == 1 && !imu_valid(&imu) && !imu.filtered[0] && !imu.sample.status);
    regs[0x3a] = 1;
    step(0);
    assert(imu.seeds == 2 && !imu_valid(&imu) && imu.filtered[0] == 32767 * GYRO_SCALE);
    failure = 0x100;
    step(0);
    assert(imu.gate.state == OBS_FAULT && imu.faults == 3 && !imu_valid(&imu));
    failure = 0;
    configure();
    regs[0x3a] = 0;
    for (unsigned i = 0; i < 50; ++i)
        step(0);
    assert(imu.faults == 4 && imu.last_error == IMU_SILENT);
    configure();
    regs[0x3a] = 1;
    for (unsigned i = 0; i < 100000; ++i)
    {
        regs[0x43] = i & 1 ? 0x80 : 0x7f;
        regs[0x44] = i & 1 ? 0 : 0xff;
        step(i % 700);
        assert(imu_valid(&imu) == (i != 0));
        assert(imu.filtered[0] >= -32768 * GYRO_SCALE && imu.filtered[0] <= 32767 * GYRO_SCALE);
    }
    assert(imu.steps == 100001 && imu.seeds == 3 && imu.faults == 4);
#if CORE_CONFIG
    const int16_t expected[][2] = {
        {INT16_MIN, 1}, {-1, INT16_MIN}, {INT16_MAX, -1}, {1, INT16_MAX}};
    const uint8_t sample[] = {0x80, 0, 0, 1, 0xff, 0xff};
    memcpy(regs + 0x3b, sample, sizeof sample);
    memcpy(regs + 0x43, sample, sizeof sample);
    imu.settings.tau_us = 0;
    for (unsigned i = 0; i < 4; ++i)
    {
        imu.settings.yaw_deg = i * 90;
        step(0);
        for (unsigned j = 0; j < 3; ++j)
        {
            int16_t value = j == 2 ? -1 : expected[i][j];
            assert(imu.sample.gyro[j] == value && imu.sample.accel[j] == value);
            assert(imu.filtered[j] == value * GYRO_SCALE);
        }
    }
    imu.dt = 0;
    imu_filter(&imu);
    assert(imu.filtered[0] == GYRO_SCALE);
#endif
    puts("PASS: setup, retry, expiry, wrap, variable dt, extrema and status backpressure");
}
