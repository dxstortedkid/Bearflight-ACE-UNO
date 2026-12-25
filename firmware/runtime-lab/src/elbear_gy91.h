/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "elbear.h"
#include "elbear_pins.h"
#include "mik32_cycles.h"
#include "mik32_hal_pcc.h"
#include "mik32_spi.h"

/* Elbear ACE UNO rev. 1.1.0, GY-91 harness: D4 MPU CS, D8 BMP CS.
 * D10 is unused. Do not select or drive the external hardware SS route. */
static inline void gy91_bus_init(void)
{
    _Static_assert(ELBEAR_BOARD_CPU_HZ == 32000000U, "Recalculate SPI divider and cycle bounds");
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    __HAL_PCC_GPIO_1_CLK_ENABLE();
    __HAL_PCC_SPI_1_CLK_ENABLE();
    ELBEAR_D8_PORT->SET = ELBEAR_D8_PIN;
    ELBEAR_D4_PORT->SET = ELBEAR_D4_PIN;
    GPIO_InitTypeDef cs = {
        .Pin = ELBEAR_D8_PIN, .Mode = HAL_GPIO_MODE_GPIO_OUTPUT, .Pull = HAL_GPIO_PULL_UP};
    HAL_GPIO_Init(ELBEAR_D8_PORT, &cs);
    cs.Pin = ELBEAR_D4_PIN;
    HAL_GPIO_Init(ELBEAR_D4_PORT, &cs);
    GPIO_InitTypeDef bus = {.Pin = ELBEAR_D11_PIN | ELBEAR_D12_PIN | ELBEAR_D13_PIN,
                            .Mode = HAL_GPIO_MODE_SERIAL,
                            .Pull = HAL_GPIO_PULL_NONE};
    HAL_GPIO_Init(GPIO_1, &bus);
    /* MIK32V2 erratum 7.2 also applies to software chip selects. */
    bus.Pin = ELBEAR_D10_NSS1IN_PIN;
    bus.Pull = HAL_GPIO_PULL_UP;
    HAL_GPIO_Init(ELBEAR_D10_NSS1IN_PORT, &bus);
    mik32_spi_start(SPI_1, SPI_CONFIG_BAUD_RATE_DIV_32_M);
}

static inline void gy91_wait_us(uint32_t us)
{
    uint32_t start = cycles();
    while (cycles() - start < us * 32U)
    {
    }
}

static inline void gy91_select(void)
{
    ELBEAR_D4_PORT->CLEAR = ELBEAR_D4_PIN;
    gy91_wait_us(1);
}

static inline void gy91_release(void)
{
    gy91_wait_us(1);
    ELBEAR_D4_PORT->SET = ELBEAR_D4_PIN;
}

/* Preserve the measured polling path in the DMA comparison images. */
#if LAB_DMA
__attribute__((always_inline))
#endif
static inline uint32_t gy91_exchange_budget(uint8_t *bytes, unsigned count, uint32_t budget)
{
    gy91_select();
    uint32_t error = mik32_spi_exchange(SPI_1, bytes, count, cycles, budget);
    if (error)
        SPI_1->ENABLE = 0;
    gy91_release();
    return error;
}

static inline uint32_t gy91_exchange(uint8_t *bytes, unsigned count)
{
    return gy91_exchange_budget(bytes, count, 32U * 400U);
}

#if LAB_DMA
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
#endif
