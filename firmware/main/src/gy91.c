/* SPDX-License-Identifier: GPL-3.0-only */
#include "gy91/bus.h"
#include "gy91/sensors.h"
#include <hal/timebase.h>
#include "rc.h"

#define SPI_READ         (0x80U)
#define MPU_SMPLRT_DIV   (0x19U)
#define MPU_CONFIG       (0x1AU)
#define MPU_GYRO_CFG     (0x1BU)
#define MPU_ACCEL_CFG    (0x1CU)
#define MPU_ACCEL_CFG2   (0x1DU)
#define MPU_ACCEL_XOUT_H (0x3BU)
#define MPU_USER_CTRL    (0x6AU)
#define MPU_PWR_MGMT_1   (0x6BU)
#define MPU_PWR_MGMT_2   (0x6CU)
#define MPU_WHO_AM_I     (0x75U)

#define BMP_CALIB_00  (0x88U)
#define BMP_ID        (0xD0U)
#define BMP_CTRL_MEAS (0xF4U)
#define BMP_CONFIG    (0xF5U)
#define BMP_PRESS_MSB (0xF7U)

static void reg_write(uint32_t dev, uint8_t reg, uint8_t val)
{
    uint8_t tx[2] = {(uint8_t)(reg & 0x7FU), val};
    gy91_transfer(dev, tx, 0, 2U);
}

static uint8_t reg_read(uint32_t dev, uint8_t reg)
{
    uint8_t tx[2] = {(uint8_t)(reg | SPI_READ), 0x00U};
    uint8_t rx[2] = {0U, 0U};
    gy91_transfer(dev, tx, rx, 2U);
    return rx[1];
}

bool gy91_init(GY91_t *st)
{
    uint8_t *z = (uint8_t *)st;
    for (uint32_t i = 0U; i < sizeof(*st); i++)
        z[i] = 0U;

#if GY91_BENCH_PROFILE
#if CFG_IMU_FLIP_180 || CFG_IMU_YAW_ROT_DEG
#error "The bench profile requires the original sensor orientation"
#endif
    /* Six-position MPU-6500 bench capture, 2026-12-23. */
    st->accel = (AccelProfile){{361, 5, 4008}, {65382, 65292, 65007}};
#else
    st->accel = (AccelProfile){{0}, {Q16_ONE, Q16_ONE, Q16_ONE}};
#endif
    gy91_bus_init();
    delay_us(10000U);

    reg_write(DEV_MPU, MPU_PWR_MGMT_1, 0x80U);
    delay_us(50000U);
    reg_write(DEV_MPU, MPU_PWR_MGMT_1, 0x01U);
    reg_write(DEV_MPU, MPU_USER_CTRL, 0x10U);
    reg_write(DEV_MPU, MPU_PWR_MGMT_2, 0x00U);
    delay_us(10000U);

    st->mpu_who_am_i = reg_read(DEV_MPU, MPU_WHO_AM_I);
    reg_write(DEV_MPU, MPU_CONFIG, 0x03U);
    reg_write(DEV_MPU, MPU_GYRO_CFG, 0x18U);
    reg_write(DEV_MPU, MPU_ACCEL_CFG, 0x10U);
    reg_write(DEV_MPU, MPU_ACCEL_CFG2, 0x03U);
    reg_write(DEV_MPU, MPU_SMPLRT_DIV, 0x01U);

#if BARO_ENABLED
    (void)reg_read(DEV_BMP, BMP_ID);
    st->bmp_chip_id = reg_read(DEV_BMP, BMP_ID);
    st->bmp_ok = (st->bmp_chip_id == 0x58U || st->bmp_chip_id == 0x60U);
    if (st->bmp_ok)
    {
        uint8_t tx[25] = {(uint8_t)(BMP_CALIB_00 | SPI_READ)}, rx[25] = {0};
        if (!gy91_transfer(DEV_BMP, tx, rx, 25U))
        {
            st->spi_errors++;
            st->bmp_ok = false;
        }
        else
            st->bmp_ok = bmp_load_coefficients(&rx[1]);
        if (st->bmp_ok)
        {
            /* An MCU reset can leave the sensor in normal mode. The BMP280
             * may ignore config writes until the current conversion ends. */
            if (reg_read(DEV_BMP, BMP_CTRL_MEAS) & 3U)
            {
                reg_write(DEV_BMP, BMP_CTRL_MEAS, 0U);
                delay_us(60000U);
            }
            reg_write(DEV_BMP, BMP_CONFIG, 0x10U);
            reg_write(DEV_BMP, BMP_CTRL_MEAS, 0x57U);
            delay_us(60000U);
            st->bmp_ok = (reg_read(DEV_BMP, BMP_CONFIG) == 0x10U &&
                          reg_read(DEV_BMP, BMP_CTRL_MEAS) == 0x57U);
        }
    }
#else
    st->bmp_chip_id = 0x00U;
    st->bmp_ok = false;
#endif

    gy91_bus_fast();
    bool ok = (st->mpu_who_am_i == 0x70U || st->mpu_who_am_i == 0x71U || st->mpu_who_am_i == 0x73U);
    gy91_cal_start(st);
    return ok;
}

RAM_FUNC bool gy91_cal_step_500hz(GY91_t *st)
{
    if (st->cal_done)
        return true;

    uint8_t imu_tx[15] = {(uint8_t)(MPU_ACCEL_XOUT_H | SPI_READ)}, imu_rx[15] = {0};
    bool bus_ok = gy91_transfer(DEV_MPU, imu_tx, imu_rx, 15U);
    rc_rx_pump();

    return calibration_sample(st, bus_ok, imu_rx);
}

void gy91_reset_zero(GY91_t *st)
{
    st->yaw_deg = 0;
    st->base_pa_q8 = st->press_pa_q8;
    st->alt_cm = 0;
    st->vz_cms = 0;
    st->vz_q8 = st->pressure_remainder = 0;
}

RAM_FUNC bool gy91_update_imu_500hz(GY91_t *st)
{
    uint32_t t0 = time_us();
    uint8_t tx[15] = {(uint8_t)(MPU_ACCEL_XOUT_H | SPI_READ)}, rx[15] = {0};

    if (!gy91_transfer(DEV_MPU, tx, rx, 15U))
    {
        st->spi_errors++;
        if (st->consec_spi_err < 0xFFFFU)
            st->consec_spi_err++;
        return false;
    }
    st->spi_imu_us = time_us() - t0;
    rc_rx_pump();

    if (!mpu_update(st, rx))
        return false;
    st->imu_step_us = time_us() - t0;
    return true;
}

RAM_FUNC uint32_t gy91_read_pressure(GY91_t *st, bool count_errors)
{
    uint8_t tx[7] = {(uint8_t)(BMP_PRESS_MSB | SPI_READ)}, rx[7] = {0};
    if (!gy91_transfer(DEV_BMP, tx, rx, 7U))
    {
        if (count_errors)
            st->spi_errors++;
        return 0;
    }
    rc_rx_pump();

    return bmp_decode(rx, &st->temp_c_x100);
}

RAM_FUNC bool gy91_update_baro_50hz(GY91_t *st)
{
    if (!st->bmp_ok)
        return false;
    uint32_t pressure = gy91_read_pressure(st, true);
    if (!pressure)
        return false;
    bmp_update(st, pressure);
    return true;
}
