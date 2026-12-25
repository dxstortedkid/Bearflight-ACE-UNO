/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Foreground experiment hooks. Timer, UART and trap handling stay in the fixture. */
static struct
{
    uint32_t iterations, state, peak_cycles, max_finish_us, late;
} work;

#if LAB_IMU
_Static_assert(LAB_ODR == 500 || LAB_ODR == 1000, "Unsupported MPU rate");
static struct
{
    uint32_t error, transfers, ready, peak_cycles, max_gap, last;
    MpuSample sample;
} imu;
#endif

static void work_start(Trial trial)
{
#if LAB_IMU
    work.iterations = 256U * trial;
    /* A transport fault latches until reset. Do not retry a partial frame. */
    imu.transfers = imu.ready = imu.peak_cycles = imu.max_gap = imu.last = 0;
    imu.sample = (MpuSample){0};
#else
    work.iterations = trial == BASELINE ? 0 : (trial == MEDIUM ? 512 : 1536);
#endif
    work.state = 1;
    work.peak_cycles = work.max_finish_us = work.late = 0;
}

#if LAB_PLACEMENT
#include "spifi.h"
#if LAB_PLACEMENT == 2
__attribute__((section(".ram_text")))
#endif
__attribute__((noipa))
#else
static inline __attribute__((always_inline))
#endif
uint32_t integer_step(uint32_t x, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        x = (x ^ (x >> 13)) * 1664525U + 1013904223U;
    return x;
}

static void work_step(uint32_t target)
{
    uint32_t start = cycles();
#if LAB_IMU
    if (!imu.error)
    {
        imu.error = mpu_sample(gy91_exchange, &imu.sample);
        uint32_t end = cycles();
        if (end - start > imu.peak_cycles)
            imu.peak_cycles = end - start;
        if (!imu.error)
        {
            ++imu.transfers;
            if (imu.sample.status & 1U)
            {
                if (imu.ready && end - imu.last > imu.max_gap)
                    imu.max_gap = end - imu.last;
                imu.last = end;
                ++imu.ready;
            }
        }
    }
#endif
    work.state = integer_step(work.state, work.iterations);
    uint32_t elapsed = cycles() - start;
    uint32_t finish = SCR1_TIMER->MTIME - target;
    if (elapsed > work.peak_cycles)
        work.peak_cycles = elapsed;
    if (finish > work.max_finish_us)
        work.max_finish_us = finish;
    if (finish >= PERIOD_US)
        ++work.late;
}

static void work_report(void)
{
#if LAB_IMU
    field("IMU source=", elbear_clock_read().source);
    field(" odr=", LAB_ODR);
    field(" error=", imu.error);
    field(" transfers=", imu.transfers);
    field(" ready=", imu.ready);
    field(" sample_cycles=", imu.peak_cycles);
    field(" gap_cycles=", imu.max_gap);
    /* Report the most recent raw codes as unsigned 16-bit patterns. */
    field(" ax=", (uint16_t)imu.sample.accel[0]);
    field(" ay=", (uint16_t)imu.sample.accel[1]);
    field(" az=", (uint16_t)imu.sample.accel[2]);
    field(" gx=", (uint16_t)imu.sample.gyro[0]);
    field(" gy=", (uint16_t)imu.sample.gyro[1]);
    field(" gz=", (uint16_t)imu.sample.gyro[2]);
#elif LAB_PLACEMENT
    field("PLACE source=", elbear_clock_read().source);
    field(" addr=", (uint32_t)integer_step);
    field(" ctrl=", SPIFI_CONFIG->CTRL);
    field(" climit=", SPIFI_CONFIG->CLIMIT);
#else
    field("LOAD source=", elbear_clock_read().source);
#endif
    field(" iterations=", work.iterations);
    field(" state=", work.state);
    field(" work_cycles=", work.peak_cycles);
    field(" finish_us=", work.max_finish_us);
    field(" late=", work.late);
}
