/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum
{
    IBUS_CHANNELS = 14,
    IBUS_BYTES = 32,
    IBUS_STALE_MS = 350
};

typedef struct
{
    uint8_t frame[IBUS_BYTES];
    unsigned used;
    uint16_t channel[IBUS_CHANNELS];
    uint32_t valid, bad_checksum, gaps, last_ms;
    bool fresh;
} ibus_t;

/** Reset the partial frame after an input gap or UART fault. */
void ibus_discard(ibus_t *rx);
/** Accept a byte. Only complete checksum-valid frames replace the last sample. */
bool ibus_feed(ibus_t *rx, uint8_t byte, uint32_t now_ms);
/** Expire stale channel values even when no more bytes arrive. */
void ibus_expire(ibus_t *rx, uint32_t now_ms);
