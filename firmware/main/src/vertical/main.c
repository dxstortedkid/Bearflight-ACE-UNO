/* SPDX-License-Identifier: GPL-3.0-only */
#include "vertical.h"
#include "gy91.h"
#include "hal/board.h"
#include "hal/timebase.h"
#include "tune_cfg.h"
#include "uart.h"

_Static_assert(LOOP_FREQ_HZ == 500 && BARO_LPF_SHIFT == 4 && BARO_ENABLED,
               "Vertical bench requires 500 Hz and the mode A barometer");

#if VERTICAL_RECORD
#include "record.h"
static RAM_FUNC void emit(VerticalRecord *r)
{
    r->crc = record_crc(r);
    const uint8_t *bytes = (const uint8_t *)r;
    for (unsigned i = 0; i < sizeof(*r); ++i)
        uart_putc((char)bytes[i]);
}
#else
static void field(int32_t value)
{
    uart_putc(' ');
    uart_put_int(value);
}

static void report(uint32_t tick, const GY91_t *imu, const Vertical *v, bool fresh)
{
    uart_putc('V');
    field(tick / 10);
    field(fresh);
    field(v->valid);
    field(imu->alt_cm);
    field(imu->vz_cms);
    field(v->height_cm / 256);
    field(v->speed_cms / 256);
    field(v->accel_cms2 / 256);
    field(v->bias_cms2 / 256);
    field(imu->roll_deg / 256);
    field(imu->pitch_deg / 256);
    field(imu->press_pa_q8);
    field(imu->temp_c_x100);
    uart_putc('\n');
}
#endif

int main(void)
{
    static GY91_t imu;
    static Vertical v;
    board_init();
#if VERTICAL_RECORD
    uart_init(board_uart_divider(500000));
    uart_puts("\n[BOOT] Bearflight RECORD | RC=OFF ESC=OFF\n");
#else
    uart_init(board_uart_divider(CFG_UART_BAUD));
    uart_puts("\n[BOOT] Bearflight VERTICAL | RC=OFF ESC=OFF\n");
#endif
    uart_flush();
    if (!gy91_init(&imu) || !imu.bmp_ok)
    {
        uart_puts("[ERROR] Check MPU and BMP\n");
        uart_flush();
        return 1;
    }
#if VERTICAL_RECORD
    uint32_t sequence = 0;
    uart_puts("[BFV1]\n");
#else
    unsigned air_slots = 0;
    uart_puts("V n baro_ok valid H Vz H_q8 Vz_q8 Az_q8 bias_q8 roll_q8 pitch_q8 P_q8 T_x100\n");
#endif
    uart_flush();
    uint32_t deadline = time_us(), late = 0, peak = 0;
    for (uint32_t tick = 0;; ++tick)
    {
        while ((int32_t)(time_us() - deadline) < 0)
        {
            uart_pump();
#if !VERTICAL_RECORD
            char key;
            if (uart_getc(&key) && imu.cal_ok && !air_slots)
            {
                if (key == 'z')
                {
                    gy91_reset_zero(&imu);
                    v = (Vertical){0};
                    uart_puts("[ZERO]\n");
                }
                else if (key == 'f')
                    air_slots = 1;
            }
#endif
        }
        uint32_t start = time_us();
        if ((uint32_t)(start - deadline) >= LOOP_PERIOD_US)
        {
            deadline = start;
            v = (Vertical){0};
            ++late;
        }
        deadline += LOOP_PERIOD_US;
        if (!imu.cal_done)
        {
            if (gy91_cal_step_500hz(&imu) && !imu.cal_ok)
            {
                uart_puts("[ERROR] IMU calibration\n");
                uart_flush();
                return 1;
            }
            continue;
        }
        bool read_ok = gy91_update_imu_500hz(&imu);
        bool ok = read_ok;
        if (!ok)
            v = (Vertical){0};
        else
            ok = vertical_predict(&v, imu.acc_g, imu.roll_deg, imu.pitch_deg);
        bool fresh = false;
        if (tick % 10 == 0)
        {
            fresh = gy91_update_baro_50hz(&imu);
            if (fresh && ok)
                vertical_correct(&v, imu.alt_cm);
#if !VERTICAL_RECORD
            /* Three 10 s cues with 20 s pauses, timed by the 50 Hz sensor slots. */
            if (air_slots)
            {
                unsigned slot = air_slots - 1;
                if (!slot)
                {
                    uart_puts("[AIR]");
                    field(tick / 10);
                    uart_putc('\n');
                }
                board_led_write(slot % 1500 < 500 && slot % 20 < 10);
                air_slots = slot == 3500 ? 0 : air_slots + 1;
            }
            report(tick, &imu, &v, fresh);
#endif
        }
#if VERTICAL_RECORD
        VerticalRecord r = {.magic = {'B', 'F'},
                            .version = 1,
                            .flags = (read_ok ? IMU_OK : 0) | (fresh ? BARO_OK : 0) |
                                     (v.valid ? ESTIMATE_VALID : 0) | (late ? TIMING_FAULT : 0),
                            .sequence = sequence++,
                            .start_us = start,
                            .acc_g = {imu.acc_g[0], imu.acc_g[1], imu.acc_g[2]},
                            .roll_deg = imu.roll_deg,
                            .pitch_deg = imu.pitch_deg,
                            .baro_cm = imu.alt_cm,
                            .baro_cms = imu.vz_cms,
                            .height_cm = v.height_cm,
                            .speed_cms = v.speed_cms,
                            .peak_us = peak};
        emit(&r);
#else
        if (tick % 500 == 0)
        {
            uart_puts("[STAT] peak_us late spi_errors");
            field(peak);
            field(late);
            field(imu.spi_errors);
            uart_putc('\n');
        }
#endif
        uint32_t end = time_us();
        if (end - start > peak)
            peak = end - start;
        if ((int32_t)(end - deadline) > 0)
            ++late;
    }
}
