/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "spi.h"
#include <stddef.h>

/* MIK32 V2.2.3, tables 83–89. The caller supplies the active SPI module and CS. */
_Static_assert(offsetof(SPI_TypeDef, TXDATA) == 0x1c && offsetof(SPI_TypeDef, RXDATA) == 0x20,
               "Unexpected MIK32 SPI register layout");

enum
{
    SPI_LAB_TIMEOUT = 0x100,
    SPI_LAB_EXCESS = 0x200,
    SPI_LAB_FAULTS = SPI_INT_STATUS_MODE_FAIL_M | SPI_INT_STATUS_RX_OVERFLOW_M |
        SPI_INT_STATUS_TX_FIFO_UNDERFLOW_M
};

static inline void mik32_spi_start(SPI_TypeDef *spi, uint32_t divider)
{
    spi->ENABLE = 0;
    spi->ENABLE = SPI_ENABLE_CLEAR_RX_FIFO_M | SPI_ENABLE_CLEAR_TX_FIFO_M;
    spi->ENABLE = 0;
    spi->INT_DISABLE = 0x7f;
    spi->INT_STATUS = 0x3f;
    (void)spi->INT_STATUS;
    spi->CONFIG = SPI_CONFIG_MASTER_M | SPI_CONFIG_MANUAL_CS_M | SPI_CONFIG_CS_NONE_M | divider;
    spi->DELAY = 0;
    spi->TX_THR = 1;
    spi->ENABLE = SPI_ENABLE_M;
}

/* In-place full duplex. Reserve one RX slot per outstanding TX byte, even if
 * the CPU is interrupted. Inspect read-clear flags from a single snapshot. */
static inline uint32_t mik32_spi_exchange(SPI_TypeDef *spi, uint8_t *bytes, unsigned count,
                                          uint32_t (*clock_cycles)(void), uint32_t budget)
{
    uint32_t start = clock_cycles();
    unsigned sent = 0, received = 0;
    for (;;)
    {
        uint32_t status = spi->INT_STATUS;
        if (status & SPI_LAB_FAULTS)
            return status & SPI_LAB_FAULTS;
        if (clock_cycles() - start >= budget)
            return SPI_LAB_TIMEOUT;
        if (status & SPI_INT_STATUS_RX_FIFO_NOT_EMPTY_M)
        {
            if (received == sent)
                return SPI_LAB_EXCESS;
            bytes[received++] = (uint8_t)spi->RXDATA;
            continue;
        }
        if (received == count && !(status & SPI_INT_STATUS_SPI_ACTIVE_M))
            return 0;
        if (sent < count && sent - received < 8 && !(status & SPI_INT_STATUS_TX_FIFO_FULL_M))
            spi->TXDATA = bytes[sent++];
    }
}
