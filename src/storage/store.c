/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "store.h"
#include "targets/elbear.h"

enum
{
    MAGIC = 0x31434642, /* BFC1, little endian */
    CHECK = 31
};
_Static_assert(sizeof(ConfigPage) == 128, "One MIK32 EEPROM row");

/* CRC-32/ISO-HDLC over the first 124 bytes, least significant byte first. */
static uint32_t checksum(const ConfigPage *page)
{
    uint32_t crc = UINT32_MAX;
    for (unsigned i = 0; i < CHECK; ++i)
    {
        crc ^= page->word[i];
        for (unsigned bit = 0; bit < 32; ++bit)
            crc = (crc >> 1) ^ ((crc & 1U) ? 0xedb88320U : 0U);
    }
    return ~crc;
}

static Store decode(const ConfigPage *page, unsigned slot)
{
    const uint32_t *w = page->word;
    Store result = {.status = STORE_UNKNOWN, .active = settings_defaults()};
    if (w[0] == 0 || w[0] == UINT32_MAX)
    {
        for (unsigned i = 1; i <= CHECK; ++i)
            if (w[i] != w[0])
                return result;
        result.status = STORE_EMPTY;
        return result;
    }
    Settings v = {.tau_us = w[3], .yaw_deg = w[4]};
    if (w[0] != MAGIC || w[1] != TARGET_ID || !settings_valid(v) || w[CHECK] != checksum(page))
        return result;
    for (unsigned i = 5; i < CHECK; ++i)
        if (w[i])
            return result;
    return (Store){.active = v, .status = STORE_VALID, .generation = w[2], .slot = slot};
}

Store store_load(const ConfigPort *port)
{
    ConfigPage page;
    Store slots[2];
    for (unsigned i = 0; i < 2; ++i)
    {
        if (!port->read(i, &page))
            return (Store){.active = settings_defaults(), .status = STORE_ERROR};
        slots[i] = decode(&page, i);
    }
    if (slots[0].status == STORE_VALID && slots[1].status == STORE_VALID)
    {
        for (unsigned i = 0; i < 2; ++i)
            if (slots[i].generation - slots[1 - i].generation == 1U)
                return slots[i];
        return (Store){.active = settings_defaults(), .status = STORE_UNKNOWN};
    }
    for (unsigned i = 0; i < 2; ++i)
        if (slots[i].status == STORE_VALID)
        {
            if (slots[1 - i].status == STORE_UNKNOWN)
                slots[i].status = STORE_RECOVERED;
            return slots[i];
        }
    return slots[0].status == STORE_UNKNOWN ? slots[0] : slots[1];
}

/* Maintenance mode only. Recheck ownership before erasing the other row. */
bool store_save(const ConfigPort *port, const Store *boot, Settings next)
{
    if (!store_writable(boot) || !settings_valid(next))
        return false;
    Store current = store_load(port);
    if (current.status != boot->status || current.slot != boot->slot ||
        current.generation != boot->generation || !settings_equal(current.active, boot->active))
        return false;
    if (settings_equal(next, current.active))
        return true;
    unsigned slot = current.status == STORE_EMPTY ? 0 : 1 - current.slot;
    ConfigPage page = {
        .word = {MAGIC, TARGET_ID, current.generation + 1U, next.tau_us, next.yaw_deg}};
    page.word[CHECK] = checksum(&page);
    if (!port->write(slot, &page))
        return false;
    Store verify = store_load(port);
    return verify.status == STORE_VALID && verify.slot == slot &&
           verify.generation == current.generation + 1U && settings_equal(verify.active, next);
}
