/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "elbear_clock.h"
#include "elbear_gy91.h"
#include "mik32_hal_usart.h"
#include "targets/elbear.h"

_Static_assert(ELBEAR_D0_PORT == GPIO_0 && ELBEAR_D1_PORT == GPIO_0 &&
                   (ELBEAR_D0_PIN | ELBEAR_D1_PIN) == PAD_USB,
               "Console routing");
_Static_assert(ELBEAR_D4_PORT == GPIO_0 && (unsigned)ELBEAR_D4_PIN == PAD_MPU_CS &&
                   ELBEAR_D8_PORT == GPIO_1 && (ELBEAR_D8_PIN << 16) == PAD_BMP_CS,
               "GY-91 selects");
_Static_assert(ELBEAR_D10_NSS1IN_PORT == GPIO_1 && ELBEAR_D11_PORT == GPIO_1 &&
                   ELBEAR_D12_PORT == GPIO_1 && ELBEAR_D13_PORT == GPIO_1 &&
                   ((ELBEAR_D10_NSS1IN_PIN | ELBEAR_D11_PIN | ELBEAR_D12_PIN | ELBEAR_D13_PIN)
                    << 16) == PAD_SPI1,
               "SPI1 routing");
_Static_assert(ELBEAR_D7_PORT == GPIO_1 && (ELBEAR_D7_PIN << 16) == PAD_RX1 &&
                   (ELBEAR_D8_PIN << 16) == PAD_TX1,
               "USART1 routing");

static inline bool board_init(void)
{
    __asm__ volatile("csrci mstatus, 8" ::: "memory");
    elbear_clock_info_t clock = elbear_clock_read();
    if (clock.source != ELBEAR_CLOCK_OSC32M || clock.nominal_hz != ELBEAR_BOARD_CPU_HZ ||
        clock.ahb_div != 1 || clock.apb_p_div != 1 || clock.apb_m_div != 1)
        return false;
    USART_HandleTypeDef tx = {.Instance = UART_0, .transmitting = Enable};
#if CORE_CLI
    tx.receiving = Enable;
#endif
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    HAL_USART_MspInit(&tx);
    UART_0->CONTROL1 = 0;
    UART_0->CONTROL2 = 0;
    UART_0->CONTROL3 = 0;
    UART_0->DIVIDER = (ELBEAR_BOARD_CPU_HZ + 57600U) / 115200U;
    uint32_t control = UART_CONTROL1_TE_M | UART_CONTROL1_UE_M;
#if CORE_CLI
    control |= UART_CONTROL1_RE_M;
#endif
    UART_0->CONTROL1 = control;
    gy91_bus_init();
    return true;
}

static inline bool console_ready(void)
{
    return UART_0->FLAGS & UART_FLAGS_TXE_M;
}

static inline void console_write(char c)
{
    UART_0->TXDATA = (uint8_t)c;
}
