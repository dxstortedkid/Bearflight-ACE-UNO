/* SPDX-License-Identifier: GPL-3.0-only */
#include "settings.h"
#include "crc16.h"
#include <assert.h>
#include <string.h>

static SettingsPage pages[2];
static unsigned writes, programmed = 32;
static int failed_read = -1;

bool settings_read_page(unsigned slot, SettingsPage *p)
{
    assert(slot < 2);
    if (failed_read == (int)slot)
        return false;
    *p = pages[slot];
    return true;
}

bool settings_write_page(unsigned slot, SettingsPage *p)
{
    assert(slot < 2);
    ++writes;
    memset(&pages[slot], 0xff, sizeof(*p));
    memcpy(&pages[slot], p, programmed * 4);
    return true; /* Force the caller to verify even a nominally successful write. */
}

static void expect(const AccelProfile *expected)
{
    AccelProfile p;
    assert(settings_load(&p) == SETTINGS_VALID);
    assert(!memcmp(expected, &p, sizeof(p)));
}

int main(void)
{
    const AccelProfile identity = {{0}, {65536, 65536, 65536}};
    const AccelProfile bench = {{361, 5, 4008}, {65382, 65292, 65007}};
    AccelProfile p = identity;
    assert(crc16_ccitt_false("123456789", 9) == 0x29b1);
    assert(settings_load(&p) == SETTINGS_EMPTY);
    memset(pages, 0xff, sizeof(pages));
    assert(settings_load(&p) == SETTINGS_EMPTY);
    pages[1].word[30] = 123;
    assert(settings_load(&p) == SETTINGS_LOCKED && !settings_save(&bench));
    memset(pages, 0, sizeof(pages));
    p.offset[2] = INT32_MIN;
    assert(!settings_save(&p));
    p = identity;
    p.gain[1] = 0;
    assert(!settings_save(&p) && !writes);
    assert(settings_save(&bench) && settings_save(&bench) && writes == 1);
    expect(&bench);
    failed_read = 1;
    p = identity;
    assert(settings_load(&p) == SETTINGS_IO_ERROR && !memcmp(&p, &identity, sizeof(p)));
    assert(!settings_save(&identity) && writes == 1);
    failed_read = -1;
    for (programmed = 0; programmed < 32; ++programmed)
    {
        memset(&pages[1], 0xff, sizeof(pages[1]));
        assert(!settings_save(&identity));
        expect(&bench);
    }
    assert(!settings_save(&identity)); /* Damaged peer is write protected. */
    memset(&pages[1], 0, sizeof(pages[1]));
    assert(settings_save(&identity));
    expect(&identity);
    for (unsigned bit = 0; bit < 1024; ++bit)
    {
        pages[1].word[bit / 32] ^= 1U << (bit % 32);
        expect(&bench);
        pages[1].word[bit / 32] ^= 1U << (bit % 32);
    }
    pages[1].word[1] = UINT32_MAX;
    pages[1].word[31] = crc16_ccitt_false(&pages[1], 124);
    memset(&pages[0], 0, sizeof(pages[0]));
    assert(settings_save(&bench) && pages[0].word[1] == 0);
    expect(&bench);
    assert(settings_save(&identity));
    expect(&identity);
}
