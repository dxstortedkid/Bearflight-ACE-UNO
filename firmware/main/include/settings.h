/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "accel.h"

/* Two 128-byte pages. Only the storage backend knows the physical addresses. */
typedef struct
{
    uint32_t word[32];
} SettingsPage;

typedef enum
{
    SETTINGS_EMPTY,
    SETTINGS_VALID,
    SETTINGS_LOCKED,
    SETTINGS_IO_ERROR
} SettingsStatus;

SettingsStatus settings_load(AccelProfile *profile);
bool settings_save(const AccelProfile *profile);
bool settings_read_page(unsigned slot, SettingsPage *page);
bool settings_write_page(unsigned slot, SettingsPage *page);
