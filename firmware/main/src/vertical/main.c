/* SPDX-License-Identifier: GPL-3.0-only */
#include "vertical.h"
#include "gy91.h"
#include "hal/board.h"
#include "hal/timebase.h"
#include "tune_cfg.h"
#include "uart.h"

_Static_assert(LOOP_FREQ_HZ == 500 && BARO_LPF_SHIFT == 4 && BARO_ENABLED,
               "Vertical bench requires 500 Hz and the mode A barometer");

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
    uart_putc('\n');
}

int main(void)
{
    static GY91_t imu;
    static Vertical v;
    board_init();
    uart_init(board_uart_divider(CFG_UART_BAUD));
    uart_puts("\n[BOOT] Bearflight VERTICAL | RC=OFF ESC=OFF\n");
    uart_flush();
    if (!gy91_init(&imu) || !imu.bmp_ok)
    {
        uart_puts("[ERROR] Check MPU and BMP\n");
        uart_flush();
        return 1;
    }
    uart_puts("V n baro_ok valid H Vz H_q8 Vz_q8 Az_q8 bias_q8 roll_q8 pitch_q8\n");
    uart_flush();
    uint32_t deadline = time_us(), late = 0, peak = 0;
    for (uint32_t tick = 0;; ++tick)
    {
        while ((int32_t)(time_us() - deadline) < 0)
        {
            uart_pump();
            char key;
            if (uart_getc(&key) && key == 'z' && imu.cal_ok)
            {
                gy91_reset_zero(&imu);
                v = (Vertical){0};
                uart_puts("[ZERO]\n");
            }
        }
        uint32_t start = time_us();
        if ((uint32_t)(start - deadline) >= LOOP_PERIOD_US)
        {
            deadline = start;
            v = (Vertical){0};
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
        bool ok = gy91_update_imu_500hz(&imu);
        if (!ok)
            v = (Vertical){0};
        else
            ok = vertical_predict(&v, imu.acc_g, imu.roll_deg, imu.pitch_deg);
        if (tick % 10 == 0)
        {
            bool fresh = gy91_update_baro_50hz(&imu);
            if (fresh && ok)
                vertical_correct(&v, imu.alt_cm);
            report(tick, &imu, &v, fresh);
        }
        if (tick % 500 == 0)
        {
            uart_puts("[STAT] peak_us late spi_errors");
            field(peak);
            field(late);
            field(imu.spi_errors);
            uart_putc('\n');
        }
        uint32_t end = time_us();
        if (end - start > peak)
            peak = end - start;
        if ((int32_t)(end - deadline) > 0)
            ++late;
    }
}
