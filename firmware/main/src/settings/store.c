/* SPDX-License-Identifier: GPL-3.0-only */
#include "settings.h"
#include "crc16.h"
#include <string.h>

/* Little-endian BFA1: version 1, MPU6500, original mounting, +/-8 g. */
#define MAGIC 0x31414642U
enum
{
    HEADER,
    GENERATION,
    PROFILE,
    CHECK = 31
};
_Static_assert(sizeof(SettingsPage) == 128 && sizeof(AccelProfile) == 24, "Unexpected layout");

static bool plausible(const AccelProfile *p)
{
    for (unsigned i = 0; i < 3; ++i)
    {
        /* Same span and offset limits as accel_fit(). */
        if (p->offset[i] < -8192 || p->offset[i] > 8192 ||
            p->gain[i] < ((1LL << 32) + 36000) / 72000 ||
            p->gain[i] > ((1LL << 32) + 29600) / 59200)
            return false;
    }
    return true;
}

static SettingsStatus decode(const SettingsPage *page, AccelProfile *profile)
{
    const uint32_t *w = page->word;
    if (w[HEADER] == 0 || w[HEADER] == UINT32_MAX)
    {
        for (unsigned i = 1; i <= CHECK; ++i)
            if (w[i] != w[HEADER])
                return SETTINGS_LOCKED;
        return SETTINGS_EMPTY;
    }
    if (w[HEADER] != MAGIC || w[CHECK] != crc16_ccitt_false(w, CHECK * sizeof(*w)))
        return SETTINGS_LOCKED;
    memcpy(profile, &w[PROFILE], sizeof(*profile));
    return plausible(profile) ? SETTINGS_VALID : SETTINGS_LOCKED;
}

/* Read through a damaged peer, but never overwrite an unrecognized page. */
static SettingsStatus scan(AccelProfile *profile, unsigned *slot, uint32_t *generation,
                           bool *locked)
{
    SettingsStatus result = SETTINGS_EMPTY;
    *locked = false;
    for (unsigned i = 0; i < 2; ++i)
    {
        SettingsPage page;
        AccelProfile candidate;
        if (!settings_read_page(i, &page))
            return SETTINGS_IO_ERROR;
        SettingsStatus state = decode(&page, &candidate);
        if (state == SETTINGS_LOCKED)
            *locked = true;
        if (state != SETTINGS_VALID)
            continue;
        uint32_t seq = page.word[GENERATION];
        if (result == SETTINGS_VALID)
        {
            if (seq == *generation - 1U)
                continue;
            if (seq != *generation + 1U)
                return SETTINGS_LOCKED;
        }
        *profile = candidate;
        *slot = i;
        *generation = seq;
        result = SETTINGS_VALID;
    }
    return result == SETTINGS_EMPTY && *locked ? SETTINGS_LOCKED : result;
}

SettingsStatus settings_load(AccelProfile *profile)
{
    AccelProfile candidate;
    unsigned slot;
    uint32_t generation;
    bool locked;
    SettingsStatus status = scan(&candidate, &slot, &generation, &locked);
    if (status == SETTINGS_VALID)
        *profile = candidate;
    return status;
}

bool settings_save(const AccelProfile *profile)
{
    if (!plausible(profile))
        return false;
    AccelProfile current;
    unsigned slot = 1;
    uint32_t generation = 0;
    bool locked;
    SettingsStatus state = scan(&current, &slot, &generation, &locked);
    if (locked || (state != SETTINGS_EMPTY && state != SETTINGS_VALID))
        return false;
    if (state == SETTINGS_VALID && !memcmp(profile, &current, sizeof(current)))
        return true;
    SettingsPage page = {.word = {MAGIC, generation + 1U}}, check;
    memcpy(&page.word[PROFILE], profile, sizeof(*profile));
    page.word[CHECK] = crc16_ccitt_false(&page, CHECK * sizeof(uint32_t));
    slot ^= 1U;
    return settings_write_page(slot, &page) && settings_read_page(slot, &check) &&
           !memcmp(&page, &check, sizeof(page));
}
