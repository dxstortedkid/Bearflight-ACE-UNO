/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Physical pad masks: bank 0 in the low half, bank 1 in the high half.
 * The BMP select stays reserved even when only the MPU is sampled. */
enum
{
    TARGET_ID = 0x01100001,
    TARGET_EEPROM = 0x1e00,
    PAD_USB = (1U << 5) | (1U << 6),
    PAD_SPI1 = 15U << 16,
    PAD_MPU_CS = 1U << 8,
    PAD_BMP_CS = 1U << 25,
    PAD_RX1 = 1U << 24,
    PAD_TX1 = 1U << 25,
    TARGET_RESERVED = PAD_USB | PAD_SPI1 | PAD_MPU_CS | PAD_BMP_CS
};

typedef enum
{
    TARGET_OK,
    TARGET_CONFLICT,
    TARGET_UNSUPPORTED
} TargetStatus;

/* Future routes are checked for collisions before driver availability.
 * No persisted value may enable a radio, telemetry or actuator driver. */
static inline TargetStatus target_check(bool receiver, bool telemetry, uint32_t motor_pads)
{
    uint32_t radio = (receiver ? PAD_RX1 : 0U) | (telemetry ? PAD_TX1 : 0U);
    if ((radio & TARGET_RESERVED) || (motor_pads & (TARGET_RESERVED | radio)))
        return TARGET_CONFLICT;
    return (radio || motor_pads) ? TARGET_UNSUPPORTED : TARGET_OK;
}

_Static_assert(TARGET_RESERVED == PAD_USB + PAD_SPI1 + PAD_MPU_CS + PAD_BMP_CS, "Pin conflict");
