/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "vertical.h"
#include <stddef.h>

enum
{
    IMU_OK = 1,
    BARO_OK = 2,
    ESTIMATE_VALID = 4,
    TIMING_FAULT = 8
};

/* BFV1 wire layout. Only little-endian hosts are supported. */
typedef struct
{
    uint8_t magic[2], version, flags;
    uint32_t sequence, start_us;
    q16_t acc_g[3], roll_deg, pitch_deg;
    int32_t baro_cm, baro_cms;
    q16_t height_cm, speed_cms;
    uint16_t peak_us, crc;
} VerticalRecord;

_Static_assert(sizeof(VerticalRecord) == 52 && offsetof(VerticalRecord, crc) == 50,
               "Unexpected BFV1 layout");

/* CRC-16/CCITT-FALSE over all preceding bytes. */
static inline uint16_t record_crc(const VerticalRecord *r)
{
    const uint8_t *bytes = (const uint8_t *)r;
    uint16_t crc = 0xffff;
    for (unsigned i = 0; i < offsetof(VerticalRecord, crc); ++i)
    {
        crc ^= bytes[i] << 8;
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}
