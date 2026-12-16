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
    uart_puts("\n=== Bearflight refactor (500Hz SRAM Superloop) ===\n");
    uart_puts("CLK=");
    uart_puts(external_clock ? "OSC32M" : "HSI32M");
    uart_puts(CFG_MPU_CS_ON_D8 ? " | MPU(D8)=" : " | MPU(D4)=");
    uart_put_hex8(app->imu.mpu_who_am_i);
    uart_puts(app->fsm.imu_ok ? "(OK)" : "(ERR)");
    uart_puts(" | BMP(D8)=");
    uart_put_hex8(app->imu.bmp_chip_id);
    uart_puts(app->imu.bmp_ok ? "(OK)" : "(OFF)");
    uart_puts(" | ESC=");
    uart_puts(esc_proto_name(app->esc.protocol));
    uart_puts(" | RC=iBUS(D7)\n");
    print_mapping(app);
    uart_puts("Press [?] for commands/flags.\n");
}

static RAM_FUNC void print_help(App *app)
{
    uart_puts("\n--- Commands (DISARMED) ---\n");
    rc_poll(&app->rc);
    uart_puts(" [Space] E-STOP | [t] Bench ON/OFF | [a] Arm (bench) | [m] PID/Direct\n");
    rc_poll(&app->rc);
    uart_puts(" [o] Select motor (ALL/M1..M4) | [v] Reverse selected motor (DShot 20/21)\n");
    rc_poll(&app->rc);
    uart_puts(
        " [1..4,+/-] Thr | [p] DShot/PWM | [c] Cal GY-91 | [z] Zero | [b] Beep | [r] Reset\n");
    rc_poll(&app->rc);
    uart_puts(
        " PRE: 01=IMU 02=RC 04=THR 08=TILT 10=GYRO 20=SW | FLT: 01=IMU 02=RC 04=CRASH 08=ESTOP\n");
    rc_poll(&app->rc);
    print_mapping(app);
}

static RAM_FUNC void select_next_motor(Bench *bench, const ESC_t *esc)
{
    bench->direct = true;
    bench->motor = (bench->motor + 1U) % (ESC_MOTORS + 1U);
    uart_puts("\n[BENCH] Motor: ");
    if (!bench->motor)
    {
        uart_puts("ALL\n");
        return;
    }
    uint8_t index = bench->motor - 1U;
    uart_puts(esc_motor_name(index));
    uart_puts(" -> ");
    uart_puts(esc_pin_name(esc->ch_map[index]));
    uart_puts(esc->motor_rev[index] ? " [REV]\n" : " [NRM]\n");
}

static RAM_FUNC void toggle_direction(App *app)
{
    const Bench *bench = &app->bench;
    if (!bench->enabled || !bench->motor || bench->motor > ESC_MOTORS)
    {
        uart_puts("\n[ESC] Select single motor first: [t] then [o] (M1..M4)\n");
        return;
    }
    uint8_t index = bench->motor - 1U;
    esc_toggle_dir(&app->esc, index);
    uart_puts("\n[ESC] ");
    uart_puts(esc_motor_name(index));
    uart_puts(app->esc.motor_rev[index] ? " -> REV (cmd 21)\n" : " -> NRM (cmd 20)\n");
    print_mapping(app);
}

static RAM_FUNC bool bench_command(Bench *bench, char key)
{
    enum
    {
        STEP_US = 25
    };
    switch (key)
    {
    case 'a':
        bench->throttle_us = ESC_US_IDLE;
        bench->arm_requested = !bench->arm_requested;
        uart_puts(bench->arm_requested ? "\n[BENCH] Arm req\n" : "\n[BENCH] Disarm\n");
        break;
    case '1':
        bench->throttle_us = ESC_US_IDLE;
        break;
    case '2':
        bench->throttle_us = 1250;
        break;
    case '3':
        bench->throttle_us = 1500;
        break;
    case '4':
        bench->throttle_us = ESC_US_MAX_PILOT;
        break;
    case '+':
    case '=':
    case 'w':
        bench->throttle_us = bench->throttle_us <= ESC_US_MAX_LIMIT - STEP_US
                                 ? bench->throttle_us + STEP_US
                                 : ESC_US_MAX_LIMIT;
        break;
    case '-':
    case '_':
    case 's':
        bench->throttle_us = bench->throttle_us >= ESC_US_IDLE + STEP_US
                                 ? bench->throttle_us - STEP_US
                                 : ESC_US_IDLE;
        break;
    default:
        return false;
    }
    return true;
}

static RAM_FUNC CommandResult disarmed_command(App *app, char key)
{
    Bench *bench = &app->bench;
    switch (key)
    {
    case '?':
    case 'h':
        print_help(app);
        break;
    case 't':
        bench->enabled = !bench->enabled;
        bench->arm_requested = false;
        bench->throttle_us = ESC_US_IDLE;
        bench->motor = 0;
        app->fsm.arm_lockout = false;
        uart_puts(bench->enabled ? "\n[BENCH] Keyboard ON\n" : "\n[BENCH] RC ON\n");
        break;
    case 'm':
        if (bench->enabled)
        {
            bench->direct = !bench->direct;
            uart_puts(bench->direct ? "\n[BENCH] Direct\n" : "\n[BENCH] PID\n");
        }
        break;
    case 'o':
        if (bench->enabled)
            select_next_motor(bench, &app->esc);
        break;
    case 'v':
        if (app->esc.protocol == ESC_PROTO_DSHOT300)
            toggle_direction(app);
        break;
    case 'c':
        if (app->fsm.imu_ok)
        {
            gy91_cal_start(&app->imu);
            fsm_request_cal(&app->fsm);
            uart_puts("\n[GY91] Non-blocking cal started...\n");
        }
        break;
    case 'p':
    {
        ESC_Proto_t next = (app->esc.protocol + 1U) % ESC_PROTO_COUNT;
        uart_puts("\n[ESC] Reset 1.5s -> ");
        uart_puts(esc_proto_name(next));
        uart_puts("...\n");
        uart_flush();
        esc_select_proto(&app->esc, next);
        rc_flush_rx(&app->rc);
        uart_puts("[ESC] Ready.\n");
        return RESYNC_DEADLINE;
    }
    case 'b':
        esc_beep(&app->esc, DSHOT_CMD_BEEP3);
        rc_flush_rx(&app->rc);
        return RESYNC_DEADLINE;
    }
    return KEEP_DEADLINE;
}

RAM_FUNC CommandResult console_handle(App *app, char key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';

    if (app->bench.enabled && bench_command(&app->bench, key))
        return KEEP_DEADLINE;

    switch (key)
    {
    case 'r':
        app->stats.max_us = app->stats.max_cycles = app->stats.overruns = 0;
        app->imu.spi_errors = app->rc.bad_frames = app->rc.rx_errors = 0;
        uart_puts("\n[STAT] Reset\n");
        break;
    case 'z':
        gy91_reset_zero(&app->imu);
        uart_puts("\n[GY91] Yaw & Alt = 0\n");
        break;
    default:
        if (!fsm_is_armed(&app->fsm))
            return disarmed_command(app, key);
    }
    return KEEP_DEADLINE;
}
