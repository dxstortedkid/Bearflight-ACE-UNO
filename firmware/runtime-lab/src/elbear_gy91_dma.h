/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "elbear_gy91.h"
#include "mik32_spi_dma.h"

static inline uint32_t gy91_dma_start(const uint8_t *tx, uint8_t *rx, unsigned count)
{
    gy91_select();
    return dma_pair_start(DMA_CONFIG, SPI_1, DMA_SPI_1_INDEX, tx, rx, count);
}

static inline uint32_t gy91_dma_finish(uint32_t error, uint32_t start, uint32_t budget)
{
    if (!error)
        error = dma_pair_wait(DMA_CONFIG, SPI_1, cycles, start, budget);
    if (error)
        error |= dma_pair_abort(DMA_CONFIG, SPI_1, cycles, 32U * 100U);
    gy91_release();
    return error;
}
