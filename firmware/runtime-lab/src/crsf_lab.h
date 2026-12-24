/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A complete candidate from a known frame boundary, with serial sync 0xc8.
 * The transport must invalidate continuity on overrun or a missing queue byte. */
static inline bool lab_crsf_control(const uint8_t *frame, size_t size, bool continuous)
{
    if (!continuous || size < 26 || size > 64 || frame[0] != 0xc8 || frame[1] != size - 2 ||
        frame[2] != 0x16)
        return false;
    uint8_t crc = 0;
    for (size_t i = 2; i < size - 1; ++i)
    {
        crc ^= frame[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (uint8_t)((crc << 1) ^ ((crc & 0x80) ? 0xd5 : 0));
    }
    return crc == frame[size - 1];
}
