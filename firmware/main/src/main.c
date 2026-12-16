/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "uart.h"

static bool board_init(void)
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
    SCR1_TIMER_DIV = 31;
    SCR1_MTIME = 0;
    SCR1_TIMER_CTRL = 1;

    PAD2_CFG &= ~(0x03UL << (2U * PIN_LED_STATUS));
    GPIO2_DIR_OUT = 1UL << PIN_LED_STATUS;
    return external_clock;
}

int main(void)
{
    static App app;
    fsm_init(&app.fsm);
    bool external_clock = board_init();
    uart_init(UART_BAUD_DIV);
    uart_puts("\n[BOOT] Bearflight FLIGHT\n");
    uart_flush();
    bool imu_ok = gy91_init(&app.imu);
    rc_init(&app.rc);
    ctrl_reset(&app.ctrl);
    esc_init(&app.esc, CFG_ESC_PROTO_DEFAULT == 1 ? ESC_PROTO_PWM_400 : ESC_PROTO_DSHOT300);
    app.esc.slew_en = false;
    fsm_boot_complete(&app.fsm, imu_ok);

    console_startup(&app, external_clock);
    rc_flush_rx(&app.rc);
    flight_run(&app);
}
