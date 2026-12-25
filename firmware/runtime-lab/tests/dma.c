/* SPDX-License-Identifier: GPL-3.0-only */
#include "mik32_spi_dma.h"
#include <assert.h>
#include <stdio.h>

static DMA_CONFIG_TypeDef dma;
static SPI_TypeDef spi;
static uint32_t tick;

static uint32_t clock_cycles(void)
{
    return tick++;
}

static uint32_t delayed(void)
{
    if (tick == 1)
        dma.CONFIG_STATUS = DMA_PAIR;
    if (tick == 3)
        spi.INT_STATUS = 0;
    return tick++;
}

int main(void)
{
    uint8_t tx[16] = {0xba}, rx[16];
    assert(dma_pair_start(&dma, &spi, 4, tx, rx, 0) == DMA_LAB_START);
    assert(dma_pair_start(&dma, &spi, 4, tx, tx, 16) == DMA_LAB_START);
    assert(dma_pair_start(&dma, &spi, 4, tx, rx, 16) == DMA_LAB_BUSY);
    /* Passive registers cannot lower READY on enable. TX must stay off. */
    dma.CONFIG_STATUS = DMA_PAIR;
    assert(dma_pair_start(&dma, &spi, 4, tx, rx, 16) == DMA_LAB_START);
    assert(dma.CHANNELS[0].CFG == 0x80057 && !dma.CHANNELS[1].CFG);
    assert(dma.CHANNELS[0].LEN == 15 && dma.CHANNELS[1].LEN == 15);
    assert(dma.CHANNELS[0].SRC == (uint32_t)(uintptr_t)&spi.RXDATA);
    assert(dma.CHANNELS[1].DST == (uint32_t)(uintptr_t)&spi.TXDATA);
    assert(dma.CHANNELS[0].DST == (uint32_t)(uintptr_t)rx);
    assert(dma.CHANNELS[1].SRC == (uint32_t)(uintptr_t)tx);
    for (unsigned flags = 0; flags < 4096; ++flags)
    {
        dma.CONFIG_STATUS = flags;
        tick = UINT32_MAX - 2;
        uint32_t result = dma_pair_wait(&dma, &spi, clock_cycles, tick, 8);
        if (flags & 0x300)
            assert(result == DMA_LAB_BUS);
        else if ((flags & 3) == 3)
            assert(result == 0);
        else
            assert(result == SPI_LAB_TIMEOUT && tick == 6);
    }
    dma.CONFIG_STATUS = 0;
    spi.INT_STATUS = SPI_INT_STATUS_SPI_ACTIVE_M;
    tick = 0;
    assert(!dma_pair_wait(&dma, &spi, delayed, 0, 8) && tick == 5);
    spi.INT_STATUS = SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M;
    assert(dma_pair_wait(&dma, &spi, clock_cycles, tick, 8) == SPI_LAB_EXCESS);
    spi.INT_STATUS = SPI_INT_STATUS_MODE_FAIL_M;
    dma.CONFIG_STATUS = DMA_PAIR_ERRORS;
    assert(dma_pair_wait(&dma, &spi, clock_cycles, tick, 8) == (DMA_LAB_BUS | 2));
    dma.CONFIG_STATUS = 0;
    dma.CHANNELS[1].CFG = 1;
    spi.ENABLE = 1;
    spi.INT_STATUS = SPI_INT_STATUS_SPI_ACTIVE_M;
    assert(dma_pair_abort(&dma, &spi, clock_cycles, 8) == DMA_LAB_STOP);
    assert(!dma.CHANNELS[0].CFG && !dma.CHANNELS[1].CFG && !spi.ENABLE);
    tick = 0;
    assert(!dma_pair_abort(&dma, &spi, delayed, 8) && tick == 5);
    puts("PASS: DMA descriptors, 4096 status combinations, wrap, delayed SPI idle and abort");
}
