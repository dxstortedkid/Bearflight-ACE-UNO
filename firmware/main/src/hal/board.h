/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include "board_pins.h"
#include "compiler.h"
#include "elbear_board.h"

/* Returns true for OSC32M, false for the internal 32 MHz fallback. */
bool board_init(void);

FORCE_INLINE uint32_t board_uart_divider(uint32_t baud)
{
    return (ELBEAR_BOARD_CPU_HZ + baud / 2U) / baud;
}

FORCE_INLINE void board_led_write(bool on)
{
    if (on)
        GPIO2_SET_STATE = 1UL << PIN_LED_STATUS;
    else
        GPIO2_CLEAR = 1UL << PIN_LED_STATUS;
}
