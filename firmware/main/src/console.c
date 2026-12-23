/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "uart.h"

static void print_mapping(App *app)
{
    const ESC_t *esc = &app->esc;
    uart_puts(CFG_PROPS_OUT ? "MAP [PROPS-OUT]: " : "MAP [PROPS-IN]: ");
    for (unsigned i = 0; i < ESC_MOTORS; ++i)
    {
        rc_poll(&app->rc);
        uart_puts(esc_motor_name(i));
        uart_puts("->");
        uart_puts(esc_pin_name(esc->ch_map[i]));
        uart_puts(esc->motor_rev[i] ? "(REV) " : "(NRM) ");
    }
    uart_putc('\n');
}

void console_startup(App *app, bool external_clock)
{
    uart_puts("CLK=");
    uart_puts(external_clock ? "OSC32M" : "HSI32M");
    uart_puts(CFG_MPU_CS_ON_D8 ? " | MPU(D8)=" : " | MPU(D4)=");
    uart_put_hex8(app->imu.mpu_who_am_i);
    uart_puts(app->fsm.imu_detected ? "(OK)" : "(ERR)");
    uart_puts(" | BMP(D8)=");
    uart_put_hex8(app->imu.bmp_chip_id);
    uart_puts(app->imu.bmp_ok ? "(OK)" : "(OFF)");
    uart_puts(" | ESC=");
    uart_puts(esc_proto_name(app->esc.protocol));
    uart_puts(rc_enabled() ? " | RC=iBUS(D7)\n" : " | RC=OFF (stub)\n");
    print_mapping(app);
    uart_puts("Press [?] for commands/flags.\n");
}

RAM_FUNC void console_handle(App *app, char key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';

    switch (key)
    {
    case '?':
    case 'h':
        if (fsm_is_armed(&app->fsm))
            break;
        uart_puts("\n[FLIGHT] Space E-STOP | k acknowledge E-STOP | r reset statistics\n");
        rc_poll(&app->rc);
        uart_puts(" c calibrate | z zero yaw/altitude | ? help\n");
        uart_puts(" p timing report | s pause/resume telemetry\n");
        rc_poll(&app->rc);
        uart_puts(" PRE: 01=IMU 02=RC 04=THR 08=TILT 10=GYRO 20=SW\n");
        uart_puts(" FLT: 01=IMU 02=RC 04=CRASH 08=ESTOP 10=STATE\n");
        break;
    case 'p':
        if (!fsm_is_armed(&app->fsm))
            profile_print(app);
        break;
    case 's':
        if (!fsm_is_armed(&app->fsm))
        {
            app->telemetry_paused = !app->telemetry_paused;
            uart_puts(app->telemetry_paused ? "\n[TELEM] OFF\n" : "\n[TELEM] ON\n");
        }
        break;
    case 'r':
        app->stats.profile = (TickProfile){0};
        app->stats.max_us = app->stats.max_cycles = app->stats.overruns = 0;
        app->imu.spi_errors = app->rc.bad_frames = app->rc.rx_errors = 0;
        uart_puts("\n[STAT] Reset\n");
        break;
    case 'k':
        if (app->fsm.state == FSM_FAILSAFE && (app->fsm.fault_mask & FAULT_ESTOP))
            app->acknowledge = true;
        break;
    case 'c':
        if (fsm_request_cal(&app->fsm))
        {
            gy91_cal_start(&app->imu);
            uart_puts("\n[GY91] Calibration started\n");
        }
        break;
    case 'z':
        if (app->fsm.state == FSM_DISARMED || app->fsm.state == FSM_READY)
        {
            gy91_reset_zero(&app->imu);
            uart_puts("\n[GY91] Yaw & Alt = 0\n");
        }
        break;
    }
}
