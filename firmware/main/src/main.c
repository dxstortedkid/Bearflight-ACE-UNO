/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "hal/board.h"
#include "uart.h"
#if ACCEL_STORAGE
#include "settings.h"
_Static_assert(!CFG_IMU_FLIP_180 && !CFG_IMU_YAW_ROT_DEG, "Stored profile requires original axes");
#endif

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
#if ACCEL_STORAGE
    if (external_clock && imu_ok && app.imu.mpu_who_am_i == 0x70 && !rc_enabled())
    {
        SettingsStatus state = settings_load(&app.imu.accel);
        app.storage_enabled = state == SETTINGS_EMPTY || state == SETTINGS_VALID;
        if (state == SETTINGS_VALID)
            uart_puts("[EEPROM] Profile loaded\n");
        else if (state == SETTINGS_EMPTY)
            uart_puts("[EEPROM] Empty; using build defaults\n");
        else
            uart_puts("[EEPROM] Locked or read failed; using build defaults\n");
    }
    else
        uart_puts("[EEPROM] Disabled: check clock, MPU and receiver configuration\n");
#endif
    ctrl_reset(&app.ctrl);
    esc_init(&app.esc, CFG_ESC_PROTO_DEFAULT == 1 ? ESC_PROTO_PWM_400 : ESC_PROTO_DSHOT300);
    app.esc.slew_en = false;
    fsm_boot_complete(&app.fsm, imu_ok);

    console_startup(&app, external_clock);
    rc_flush_rx(&app.rc);
    flight_run(&app);
}
