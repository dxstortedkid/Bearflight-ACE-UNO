/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "config/settings.h"

typedef struct
{
    uint32_t word[32];
} ConfigPage;

typedef struct
{
    bool (*read)(unsigned slot, ConfigPage *page);
    bool (*write)(unsigned slot, ConfigPage *page);
} ConfigPort;

typedef enum
{
    STORE_ERROR,
    STORE_EMPTY,
    STORE_VALID,
    STORE_RECOVERED,
    STORE_UNKNOWN
} StoreStatus;

typedef struct
{
    Settings active;
    StoreStatus status;
    uint32_t generation;
    unsigned slot;
} Store;

static inline bool store_writable(const Store *s)
{
    return s->status == STORE_EMPTY || s->status == STORE_VALID;
}

Store store_load(const ConfigPort *port);
bool store_save(const ConfigPort *port, const Store *boot, Settings next);
extern const ConfigPort eeprom_port;
