/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "hal/board.h"
#include "uart.h"

int main(void)
{
    static App app;
    fsm_init(&app.fsm);
    bool external_clock = board_init();
    uart_init(board_uart_divider(CFG_UART_BAUD));
    uart_puts(rc_enabled() ? "\n[BOOT] Bearflight FLIGHT\n" : "\n[BOOT] Bearflight RC OFF\n");
    uart_flush();
    bool imu_ok = gy91_init(&app.imu);
    rc_init(&app.rc, board_uart_divider(115200U));
    ctrl_reset(&app.ctrl);
    esc_init(&app.esc, CFG_ESC_PROTO_DEFAULT == 1 ? ESC_PROTO_PWM_400 : ESC_PROTO_DSHOT300);
    app.esc.slew_en = false;
    fsm_boot_complete(&app.fsm, imu_ok);

    console_startup(&app, external_clock);
    rc_flush_rx(&app.rc);
    flight_run(&app);
}
