/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "console_rx.h"
#include "epic.h"
#include "mik32_hal_pcc.h"
#include "uart.h"

enum
{
    CONSOLE_IRQ = 1U << EPIC_LINE_UART_0_S,
    RX_ERRORS = UART_FLAGS_ORE_M | UART_FLAGS_FE_M | UART_FLAGS_NF_M | UART_FLAGS_PE_M
};

/* This profile owns the sole external interrupt. A stuck source must
 * not starve timer releases. A cutoff requires a reset to resume RX. */
static unsigned entries;

static inline void uart_start(void)
{
    __HAL_PCC_EPIC_CLK_ENABLE();
    EPIC->MASK_LEVEL_CLEAR = UINT32_MAX;
    EPIC->MASK_EDGE_CLEAR = UINT32_MAX;
    UART_0->FLAGS = RX_ERRORS | UART_FLAGS_RXNE_M;
    EPIC->CLEAR = CONSOLE_IRQ;
    EPIC->MASK_LEVEL_SET = CONSOLE_IRQ;
    UART_0->CONTROL1 |= UART_CONTROL1_RXNEIE_M;
}

static inline __attribute__((always_inline)) void uart_receive(void)
{
    if (++entries > 24)
    {
        __asm__ volatile("csrc mie, %0" : : "r"(MIE_MEIE) : "memory");
        EPIC->MASK_LEVEL_CLEAR = CONSOLE_IRQ;
        rx_push(&console_rx, 0, true);
        return;
    }
    uint32_t flags = UART_0->FLAGS;
    uint8_t byte = 0;
    if (flags & UART_FLAGS_RXNE_M)
        byte = UART_0->RXDATA;
    uint32_t errors = flags & RX_ERRORS;
    if (errors)
        UART_0->FLAGS = errors;
    if (errors || (flags & UART_FLAGS_RXNE_M))
        rx_push(&console_rx, byte, errors != 0);
    EPIC->CLEAR = CONSOLE_IRQ;
}
