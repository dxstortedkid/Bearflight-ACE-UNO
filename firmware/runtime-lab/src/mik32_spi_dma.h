/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "dma_config.h"
#include "mik32_spi.h"

/* Dedicated lab channels: RX 0, TX 1. MIK32 V2.2.3 tables 8–12, pp. 170–171. */
_Static_assert(offsetof(DMA_CONFIG_TypeDef, CONFIG_STATUS) == 0x40, "Unexpected DMA layout");
enum
{
    DMA_PAIR = DMA_STATUS_READY(0) | DMA_STATUS_READY(1),
    DMA_PAIR_ERRORS = DMA_PAIR << DMA_STATUS_CHANNEL_BUS_ERROR_S,
    DMA_LAB_BUSY = 0x2000,
    DMA_LAB_BUS = 0x4000,
    DMA_LAB_STOP = 0x8000,
    DMA_LAB_START = 0x10000
};

static inline void dma_fence(void)
{
#ifdef __riscv
    __asm__ volatile("fence iorw, iorw" ::: "memory");
#endif
}

static inline void dma_pair_disable(DMA_CONFIG_TypeDef *dma)
{
    /* Stop feeding TX first. Never read-modify-write the status view of CFG. */
    dma->CHANNELS[1].CFG = 0;
    dma->CHANNELS[0].CFG = 0;
    dma_fence();
}

/* The caller owns both channels and supplies distinct, persistent SRAM buffers. */
static inline uint32_t dma_pair_start(DMA_CONFIG_TypeDef *dma, SPI_TypeDef *spi, unsigned request,
                                      const uint8_t *tx, uint8_t *rx, unsigned count)
{
    if (!count || request > 15 || tx == rx)
        return DMA_LAB_START;
    if ((dma->CONFIG_STATUS & DMA_PAIR) != DMA_PAIR)
        return DMA_LAB_BUSY;
    dma_pair_disable(dma); /* MIK32V2 erratum 12.1.1. */
    DMA_CHANNEL_TypeDef *in = &dma->CHANNELS[0], *out = &dma->CHANNELS[1];
    in->SRC = (uint32_t)(uintptr_t)&spi->RXDATA;
    in->DST = (uint32_t)(uintptr_t)rx;
    out->SRC = (uint32_t)(uintptr_t)tx;
    out->DST = (uint32_t)(uintptr_t)&spi->TXDATA;
    in->LEN = count - 1;
    out->LEN = count - 1;
    dma_fence();
    in->CFG = DMA_CH_CFG_ENABLE_M | DMA_CH_CFG_PRIOR_M | DMA_CH_CFG_READ_REQUEST(request) |
              DMA_CH_CFG_WRITE_MODE_MEMORY_M | DMA_CH_CFG_WRITE_INCREMENT_M;
    /* Before any clocks, RX must be waiting. Reject stale READY. */
    if (dma->CONFIG_STATUS & DMA_STATUS_READY(0))
        return DMA_LAB_START;
    out->CFG = DMA_CH_CFG_ENABLE_M | (2U << DMA_CH_CFG_PRIOR_S) |
               DMA_CH_CFG_WRITE_REQUEST(request) | DMA_CH_CFG_READ_MODE_MEMORY_M |
               DMA_CH_CFG_READ_INCREMENT_M;
    return 0;
}

static inline uint32_t dma_pair_wait(DMA_CONFIG_TypeDef *dma, SPI_TypeDef *spi,
                                     uint32_t (*clock_cycles)(void), uint32_t start,
                                     uint32_t budget)
{
    for (;;)
    {
        uint32_t channels = dma->CONFIG_STATUS;
        uint32_t status = spi->INT_STATUS;
        uint32_t fault = status & SPI_LAB_FAULTS;
        if (channels & DMA_PAIR_ERRORS)
            fault |= DMA_LAB_BUS;
        if (fault)
            return fault;
        if (clock_cycles() - start >= budget)
            return SPI_LAB_TIMEOUT;
        if ((channels & DMA_PAIR) == DMA_PAIR && !(status & SPI_INT_STATUS_SPI_ACTIVE_M))
        {
            dma_fence();
            return (status & SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M) ? SPI_LAB_EXCESS : 0;
        }
    }
}

static inline uint32_t dma_pair_abort(DMA_CONFIG_TypeDef *dma, SPI_TypeDef *spi,
                                      uint32_t (*clock_cycles)(void), uint32_t budget)
{
    uint32_t start = clock_cycles();
    uint32_t fault = 0;
    dma_pair_disable(dma);
    spi->ENABLE = 0;
    for (;;)
    {
        uint32_t channels = dma->CONFIG_STATUS;
        uint32_t status = spi->INT_STATUS;
        fault |= status & SPI_LAB_FAULTS;
        if (channels & DMA_PAIR_ERRORS)
            fault |= DMA_LAB_BUS;
        if (clock_cycles() - start >= budget)
            return DMA_LAB_STOP | fault;
        if ((channels & DMA_PAIR) == DMA_PAIR && !(status & SPI_INT_STATUS_SPI_ACTIVE_M))
        {
            dma_fence();
            return fault;
        }
    }
}
