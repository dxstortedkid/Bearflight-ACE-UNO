/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* The MIK32 SDK copies .ram_text to SRAM during startup. */
#ifdef __riscv
#define IBUS_RAM __attribute__((section(".ram_text")))
#else
#define IBUS_RAM
#endif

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
    uint16_t low[IBUS_CHANNELS], high[IBUS_CHANNELS];
    uint32_t transitions[2];
    uint32_t valid, bad_checksum, gaps, last_ms;
    bool fresh;
} ibus_t;

/** Reset the partial frame after an input gap or UART fault. */
IBUS_RAM void ibus_discard(ibus_t *rx);
/** Accept a byte. Only complete checksum-valid frames replace the last sample. */
IBUS_RAM bool ibus_feed(ibus_t *rx, uint8_t byte, uint32_t now_ms);
/** Expire stale channel values even when no more bytes arrive. */
IBUS_RAM void ibus_expire(ibus_t *rx, uint32_t now_ms);
