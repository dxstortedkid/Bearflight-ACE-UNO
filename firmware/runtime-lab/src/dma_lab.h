/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once

/* Same binary, same two arithmetic calls. Only trial 2 moves the first call
 * between DMA launch and completion. No CPU access to a live DMA buffer. */
enum
{
    DMA_PREFIX = 80,
    COPY_ERROR = 0x20000
};
static uint8_t dma_tx[16], dma_rx[16];
typedef struct
{
    Trial mode;
    uint32_t setup, wait, busy, copies;
#if LAB_CONTEND
    uint32_t concurrent, sample_sum, work_sum;
#endif
} DmaBench;
static DmaBench bench;
static uint32_t abort_cycles, abort_busy, recovered_id;

#if LAB_CONTEND
static uint8_t copy_src[512], copy_dst[512];
static bool copy_enabled;

static uint32_t copy_start(void)
{
    DMA_CHANNEL_TypeDef *channel = &DMA_CONFIG->CHANNELS[2];
    if (!(DMA_CONFIG->CONFIG_STATUS & DMA_STATUS_READY(2)))
        return COPY_ERROR;
    channel->CFG = 0;
    copy_dst[sizeof copy_dst - 1] = 0;
    channel->SRC = (uint32_t)(uintptr_t)copy_src;
    channel->DST = (uint32_t)(uintptr_t)copy_dst;
    channel->LEN = sizeof copy_src - 1;
    dma_fence();
    channel->CFG = DMA_CH_CFG_ENABLE_M | DMA_CH_CFG_READ_MODE_MEMORY_M |
                   DMA_CH_CFG_WRITE_MODE_MEMORY_M | DMA_CH_CFG_READ_INCREMENT_M |
                   DMA_CH_CFG_WRITE_INCREMENT_M;
    return 0;
}

static uint32_t copy_finish(void)
{
    uint32_t start = cycles();
    while (!(DMA_CONFIG->CONFIG_STATUS & DMA_STATUS_READY(2)))
        if (cycles() - start >= 32U * 400U)
        {
            DMA_CONFIG->CHANNELS[2].CFG = 0;
            return COPY_ERROR;
        }
    dma_fence();
    if ((DMA_CONFIG->CONFIG_STATUS & (1U << (DMA_STATUS_CHANNEL_BUS_ERROR_S + 2))) ||
        copy_dst[sizeof copy_dst - 1] != 255)
        return COPY_ERROR;
    ++bench.copies;
    return 0;
}
#endif

static uint32_t dma_transfer(uint8_t *frame, unsigned count)
{
    if (count > sizeof dma_tx || !count)
        return DMA_LAB_START;
    uint32_t start = cycles();
    for (unsigned i = 0; i < count; ++i)
        dma_tx[i] = frame[i];
    dma_rx[1] = 0xff;
    uint32_t error = gy91_dma_start(dma_tx, dma_rx, count);
    uint32_t launch = cycles();
#if LAB_CONTEND
    /* A single READY snapshot distinguishes actual overlap from a copy
     * that already finished while the processor programmed SPI DMA. */
    if (!(DMA_CONFIG->CONFIG_STATUS & (DMA_STATUS_READY(0) | DMA_STATUS_READY(2))))
        ++bench.concurrent;
#endif
    if (!error && bench.mode == HEAVY)
        work.state = integer_step(work.state, DMA_PREFIX);
    uint32_t before = cycles();
    if (!(DMA_CONFIG->CONFIG_STATUS & DMA_STATUS_READY(0)))
        ++bench.busy;
    error = gy91_dma_finish(error, launch, 32U * 400U);
    uint32_t wait = cycles() - before;
    if (wait > bench.wait)
        bench.wait = wait;
    if (launch - start > bench.setup)
        bench.setup = launch - start;
    if (!error)
        for (unsigned i = 0; i < count; ++i)
            frame[i] = dma_rx[i];
    return error;
}

/* Once per group, expire a read while RX is still busy. Only this diagnostic
 * may restart after a confirmed stop. A real acquisition error stays latched. */
static uint32_t dma_abort_test(void)
{
    recovered_id = 0;
    dma_tx[0] = 0x80 | 0x3a;
    uint32_t error = gy91_dma_start(dma_tx, dma_rx, sizeof dma_tx);
    uint32_t start = cycles();
    if (!error)
        error = dma_pair_wait(DMA_CONFIG, SPI_1, cycles, start, 32U * 32U);
    abort_busy = !(DMA_CONFIG->CONFIG_STATUS & DMA_STATUS_READY(0));
    uint32_t stop = cycles();
    uint32_t cleanup = dma_pair_abort(DMA_CONFIG, SPI_1, cycles, 32U * 100U);
    gy91_release();
    abort_cycles = cycles() - stop;
    if (error != SPI_LAB_TIMEOUT || !abort_busy || cleanup)
        return DMA_LAB_STOP | error | cleanup;
    gy91_bus_init();
    uint8_t id = 0;
    error = mpu_probe(dma_transfer, &id);
    recovered_id = id;
    return error;
}

static void dma_lab_prepare(Trial trial)
{
    if (trial == BASELINE && !imu.error)
    {
        bench.mode = BASELINE;
        imu.error = dma_abort_test();
    }
    bench = (DmaBench){.mode = trial};
#if LAB_CONTEND
    /* Start with a control group. Alternate after each three-window group. */
    static bool next_copy;
    if (trial == BASELINE)
    {
        copy_enabled = next_copy;
        next_copy = !next_copy;
    }
    if (!imu.error)
        for (unsigned i = 0; i < sizeof copy_src; ++i)
        {
            copy_src[i] = (uint8_t)i;
            copy_dst[i] = (uint8_t)~i;
        }
#endif
}

static uint32_t dma_lab_sample(void)
{
#if LAB_CONTEND
    if (copy_enabled && copy_start())
        return COPY_ERROR;
#endif
    uint32_t error = mpu_sample(bench.mode == BASELINE ? gy91_exchange : dma_transfer, &imu.sample);
#if LAB_CONTEND
    if (copy_enabled)
        error |= copy_finish();
#endif
    return error;
}

static void dma_lab_report(void)
{
#if LAB_CONTEND
    if (copy_enabled && !imu.error)
        for (unsigned i = 0; i < sizeof copy_dst; ++i)
            if (copy_dst[i] != copy_src[i])
                imu.error = COPY_ERROR;
#endif
    field("DMA source=", elbear_clock_read().source);
    field(" setup=", bench.setup);
    field(" wait=", bench.wait);
    field(" busy=", bench.busy);
    field(" copies=", bench.copies);
#if LAB_CONTEND
    field(" concurrent=", bench.concurrent);
    field(" sample_sum=", bench.sample_sum);
    field(" work_sum=", bench.work_sum);
#endif
    field(" abort=", abort_cycles);
    field(" active=", abort_busy);
    field(" id=", recovered_id);
}
