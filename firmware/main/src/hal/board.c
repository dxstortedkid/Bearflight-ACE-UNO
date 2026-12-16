/* SPDX-License-Identifier: GPL-3.0-only */
#include "board.h"
#include "elbear_pins.h"

_Static_assert(ELBEAR_BOARD_CPU_HZ == 32000000UL, "Flight timing requires a 32 MHz board");
/* Check both port and bit: D4 and D7 share a bit number on different ports. */
#define CHECK_PIN(name, port, bit)                                                                 \
    _Static_assert(ELBEAR_##name##_PORT == (port) && ELBEAR_##name##_PIN == (1U << (bit)),         \
                   #name " does not match the Elbear BSP")
CHECK_PIN(LED, GPIO_2, PIN_LED_STATUS);
CHECK_PIN(D7, GPIO_1, PIN_IBUS_RX);
CHECK_PIN(D8, GPIO_1, PIN_BMP_CSB);
#if CFG_MPU_CS_ON_D8
CHECK_PIN(D8, GPIO_1, MPU_CS_PIN);
#else
CHECK_PIN(D4, GPIO_0, MPU_CS_PIN);
#endif
CHECK_PIN(SEL_NSS0, GPIO_1, PIN_SEL_NSS0_D9);
CHECK_PIN(D3, GPIO_0, 0);
CHECK_PIN(D5, GPIO_0, 1);
CHECK_PIN(D6, GPIO_0, 2);
CHECK_PIN(D9_NSS0IN, GPIO_0, 3);
_Static_assert((ELBEAR_D3_PIN | ELBEAR_D5_PIN | ELBEAR_D6_PIN | ELBEAR_D9_NSS0IN_PIN) ==
                   ESC_PINS_MASK,
               "ESC mask mismatch");

bool board_init(void)
{
    PM_CLK_APB_M_SET = (1UL << 0U) | (1UL << 3U) | (1UL << 7U);
    WU_CLOCKS_SYS &= ~(1UL << 0U);
    bool external_clock = false;
    for (volatile uint32_t i = 0; i < 50000U; ++i)
    {
        if (PM_FREQ_STATUS & PM_FREQ_OSC32M_M)
        {
            external_clock = true;
            break;
        }
    }

    PM_DIV_AHB = 0;
    PM_DIV_APB_M = 0;
    PM_DIV_APB_P = 0;
    PM_AHB_MUX = (1UL << 2U) | (external_clock ? 0U : 1U);
    PM_CLK_APB_P_SET = PM_CLK_GPIO2_M;

    /* Both clock sources are nominally 32 MHz. Use a 1 us timer tick. */
    SCR1_TIMER_CTRL = 0;
    SCR1_TIMER_DIV = ELBEAR_BOARD_CPU_HZ / 1000000UL - 1U;
    SCR1_MTIME = 0;
    SCR1_TIMER_CTRL = 1;

    PAD2_CFG &= ~(0x03UL << (2U * PIN_LED_STATUS));
    GPIO2_DIR_OUT = 1UL << PIN_LED_STATUS;
    return external_clock;
}
