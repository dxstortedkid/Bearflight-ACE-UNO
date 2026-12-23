/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdint.h>

/* CRC-16/CCITT-FALSE. */
static inline uint16_t crc16_ccitt_false(const void *data, unsigned length)
{
    const uint8_t *bytes = data;
    uint16_t crc = 0xffff;
    for (unsigned i = 0; i < length; ++i)
    {
        crc ^= bytes[i] << 8;
        for (unsigned j = 0; j < 8; ++j)
            crc = (crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0);
    }
    return crc;
}
