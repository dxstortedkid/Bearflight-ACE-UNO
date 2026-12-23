/* SPDX-License-Identifier: GPL-3.0-only */
#include "crc16.h"
#include "../gy91/bus.h"
#include "../gy91/sensors.h"
#include "../hal/board.h"
#include "../hal/timebase.h"
#include "uart.h"
#include <stddef.h>
#if IMU_MAHONY_TIMING
#include "gyro.h"
#include "mahony.h"
#endif

/* BFI1: sensor axes, no calibration, mounting rotation or software filtering. */
typedef struct
{
    uint32_t sequence, start_us;
    int16_t acc[3], temp, gyro[3];
    uint16_t peak_us, faults, crc;
} ImuFrame;

_Static_assert(LOOP_FREQ_HZ == 500 && sizeof(ImuFrame) == 28 && offsetof(ImuFrame, crc) == 26,
               "Unexpected BFI1 configuration");

int main(void)
{
    static GY91_t imu;
    bool external = board_init();
    uart_init(board_uart_divider(500000));
    if (!external || !gy91_init(&imu) || imu.mpu_who_am_i != 0x70)
    {
        uart_puts("[ERROR] Check OSC32M and MPU6500\n");
        uart_flush();
        return 1;
    }
#if IMU_MAHONY_TIMING
    Mahony attitude;
    mahony_reset(&attitude);
    uart_puts("\n[MAHONY TIMING]\n");
#endif
    uart_puts("\n[BFI1]\n");
    uart_flush();
    uint32_t deadline = time_us();
    uint16_t peak = 0, faults = 0;
    for (uint32_t n = 0;; ++n)
    {
        while ((int32_t)(time_us() - deadline) < 0)
            uart_pump();
        uint32_t start = time_us();
        deadline += LOOP_PERIOD_US;
        uint8_t tx[15] = {0xBB}, rx[15] = {0}; /* ACCEL_XOUT_H through GYRO_ZOUT_L */
        ImuFrame frame = {.sequence = n, .start_us = start, .peak_us = peak};
        bool ok = gy91_transfer(DEV_MPU, tx, rx, sizeof(tx));
        mpu_decode(rx, frame.acc, frame.gyro);
        frame.temp = (int16_t)(((uint16_t)rx[7] << 8) | rx[8]);
        if (!ok || imu_frame_is_bus_dead(frame.acc, frame.gyro))
            faults |= 1;
#if IMU_MAHONY_TIMING
        /* Time the full recorder tick with both normalization paths active.
         * Use uncalibrated inputs only for this execution-time measurement. */
        q16_t acc[3], gyro[3];
        for (unsigned i = 0; i < 3; ++i)
        {
            acc[i] = frame.acc[i] * 16;
            gyro[i] = gyro_rate_dps(frame.gyro[i], 0);
        }
        if (!mahony_update(&attitude, acc, gyro))
            faults |= 4;
#endif
        frame.faults = faults;
        frame.crc = crc16_ccitt_false(&frame, offsetof(ImuFrame, crc));
        const uint8_t *bytes = (const uint8_t *)&frame;
        for (unsigned i = 0; i < sizeof(frame); ++i)
            uart_putc((char)bytes[i]);
        uint32_t end = time_us();
        if (end - start > peak)
            peak = end - start;
        if ((int32_t)(end - deadline) > 0)
            faults |= 2;
    }
}
