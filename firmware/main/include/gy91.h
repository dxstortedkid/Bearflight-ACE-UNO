/**
 * @file gy91.h
 * @brief Драйвер модуля GY-91 (MPU-6500/9250 + BMP280) по SPI_1 (8 МГц, FIFO 8 Б).
 */
#ifndef GY91_H
#define GY91_H

#include <stdbool.h>
#include "q16.h"
#include "accel.h"

typedef struct {
    AccelProfile accel;
    int16_t  raw_acc[3];
    int16_t  raw_gyr[3];
    q16_t    gyro_bias_dps[3];

    q16_t    acc_g[3];
    q16_t    gyr_dps[3];
    q16_t    roll_deg;
    q16_t    pitch_deg;
    q16_t    yaw_deg;

    uint32_t press_pa_q8;
    uint32_t base_pa_q8;
    uint32_t press_pa;
    int32_t  temp_c_x100;
    int32_t  alt_cm;
    int32_t  vz_cms;
    int32_t  vz_q8, pressure_remainder;

    uint32_t spi_imu_us;
    uint32_t imu_step_us;
    uint32_t spi_errors;
    uint16_t consec_spi_err;
    uint16_t frozen_cnt;
    int16_t  prev_raw_gyr[3];

    uint8_t  mpu_who_am_i;
    uint8_t  bmp_chip_id;
    bool     bmp_ok;
    bool     cal_ok;
    bool     cal_done;
} GY91_t;

bool          gy91_init(GY91_t *st);
void          gy91_cal_start(GY91_t *st);
RAM_FUNC bool gy91_cal_step_500hz(GY91_t *st);
void          gy91_reset_zero(GY91_t *st);
RAM_FUNC bool gy91_update_imu_500hz(GY91_t *st);
RAM_FUNC bool gy91_update_baro_50hz(GY91_t *st);

#endif /* GY91_H */
