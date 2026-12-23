/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "uart.h"
#if ACCEL_STORAGE
#include "settings.h"
#endif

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
#if GY91_BENCH_PROFILE && !ACCEL_STORAGE
    uart_puts("ACC=bench profile\n");
#endif
    uart_puts("Press [?] for commands/flags.\n");
}

static void print_axes(const char *label, const int32_t values[3])
{
    uart_puts(label);
    for (unsigned i = 0; i < 3; ++i)
    {
        uart_putc(' ');
        uart_put_int(values[i]);
    }
    uart_putc('\n');
}

void console_accel_step(App *app, bool valid)
{
    AccelCapture *c = &app->capture;
    const GY91_t *imu = &app->imu;
    if (!valid || app->fsm.state != FSM_DISARMED)
    {
        c->remaining = 0;
        uart_puts("[ACC] Interrupted\n");
        return;
    }
    int result = accel_sample(c, imu->raw_acc, imu->raw_gyr, imu->gyro_bias_dps);
    if (result == ACC_WAIT)
        return;
    if (result == ACC_RETRY)
        uart_puts("[ACC] Check alignment and hold still; retry a\n");
    else if (result == ACC_DUPLICATE)
        uart_puts("[ACC] Duplicate\n");
    else
    {
        uart_puts("[ACC] Accepted ");
        uart_putc(result & 1 ? '-' : '+');
        uart_putc("XYZ"[result / 2]);
        uart_putc('\n');
    }
    if (c->mask == 0x3f)
        uart_puts("[ACC] Level and hold still: y apply in RAM, x discard\n");
    else
    {
        uart_puts("[ACC] Missing:");
        for (unsigned i = 0; i < 6; ++i)
            if (!(c->mask & (1U << i)))
            {
                uart_putc(' ');
                uart_putc(i & 1 ? '-' : '+');
                uart_putc("XYZ"[i / 2]);
            }
        uart_putc('\n');
    }
}

static void accel_command(App *app, char key)
{
    if (rc_enabled() || app->fsm.state != FSM_DISARMED)
        return;
    AccelCapture *c = &app->capture;
    if (key == 'x')
    {
        *c = (AccelCapture){0};
        uart_puts("[ACC] Pending measurements cleared\n");
    }
    else if (key == 'v')
    {
        print_axes("[ACC] offset Q16", app->imu.accel.offset);
        print_axes("[ACC] gain Q16", app->imu.accel.gain);
        print_axes("[GYRO] bias dps Q16", app->imu.gyro_bias_dps);
        print_axes("[ACC] filtered g Q16", app->imu.acc_g);
    }
    else if (key == 'a' && !c->remaining && c->mask != 0x3f)
    {
        accel_begin(c);
        uart_puts("[ACC] Hold still\n");
    }
    else if (key == 'y')
    {
        AccelProfile next;
        if (!accel_fit(c, &next))
        {
            uart_puts("[ACC] Incomplete or invalid fit; x to restart\n");
            return;
        }
        if (fsm_request_cal(&app->fsm))
        {
            app->imu.accel = next;
            *c = (AccelCapture){0};
            gy91_cal_start(&app->imu);
            uart_puts("[ACC] Applied in RAM; recalibrating gyro\n");
        }
    }
}

#if ACCEL_STORAGE
/* EEPROM operations can exceed a tick. Stop this receiver-free session after
 * confirmation and require reset to reload the verified profile. */
static void store_command(App *app, char key)
{
    char pending = app->pending_write;
    app->pending_write = 0;
    if (!app->storage_enabled || app->fsm.state != FSM_DISARMED || rc_enabled() ||
        app->capture.remaining || app->capture.mask)
    {
        uart_puts("[EEPROM] Unavailable or calibration pending\n");
        return;
    }
    if (key == 'w' || key == 'd')
    {
        app->pending_write = key;
        uart_puts(key == 'w' ? "[EEPROM] Save current profile? ! confirm; reset required\n"
                             : "[EEPROM] Save identity? ! confirm; reset required\n");
    }
    else if (pending == 'w' || pending == 'd')
    {
        AccelProfile identity = {{0}, {Q16_ONE, Q16_ONE, Q16_ONE}};
        uart_flush();
        bool ok = settings_save(pending == 'w' ? &app->imu.accel : &identity);
        uart_puts(ok ? "[EEPROM] Verified; reset now\n" : "[EEPROM] Save failed; reset now\n");
        uart_flush();
        for (;;)
        {
        }
    }
}
#endif

RAM_FUNC void console_handle(App *app, char key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';
#if ACCEL_STORAGE
    if (key == 'w' || key == 'd' || key == '!')
    {
        store_command(app, key);
        return;
    }
    app->pending_write = 0;
#endif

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
        if (!rc_enabled())
            uart_puts(" ACC: a capture face | x discard pending | y apply | v values\n");
#if ACCEL_STORAGE
        uart_puts(" EEPROM: w save | d identity | ! confirm and stop until reset\n");
#endif
        rc_poll(&app->rc);
        uart_puts(" PRE: 01=IMU 02=RC 04=THR 08=TILT 10=GYRO 20=SW\n");
        uart_puts(" FLT: 01=IMU 02=RC 04=CRASH 08=ESTOP 10=STATE\n");
        break;
    case 'a':
    case 'x':
    case 'y':
    case 'v':
        accel_command(app, key);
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
            app->capture.remaining = 0;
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
