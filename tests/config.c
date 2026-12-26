/* SPDX-License-Identifier: GPL-3.0-only */
#include "diagnostics/cli.h"
#include "targets/elbear.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ConfigPage pages[2];
static unsigned writes, bytes = 128;
static bool read_error, write_error;

static bool read_page(unsigned slot, ConfigPage *page)
{
    assert(slot < 2);
    *page = pages[slot];
    return !read_error;
}

static bool write_page(unsigned slot, ConfigPage *page)
{
    assert(slot < 2);
    ++writes;
    memset(&pages[slot], 0, sizeof(*page));
    memcpy(&pages[slot], page, bytes);
    return !write_error;
}

static const ConfigPort port = {read_page, write_page};

static void storage(void)
{
    Settings first = {3500, 90}, second = {0, 270};
    Store boot = store_load(&port);
    assert(boot.status == STORE_EMPTY && settings_equal(boot.active, settings_defaults()));
    assert(store_save(&port, &boot, settings_defaults()) && !writes);
    assert(!store_save(&port, &boot, (Settings){10001, 0}) && !writes);
    pages[1].word[1] = 123;
    assert(!store_save(&port, &boot, first) && store_load(&port).status == STORE_UNKNOWN);
    pages[1].word[1] = 0;
    read_error = true;
    assert(!store_save(&port, &boot, first) && store_load(&port).status == STORE_ERROR);
    read_error = false;
    assert(store_save(&port, &boot, first) && writes == 1);
    assert(pages[0].word[31] == 0xc5d21332U); /* Python zlib.crc32 */
    assert(!store_save(&port, &boot, second) && writes == 1);
    boot = store_load(&port);
    assert(boot.slot == 0 && boot.generation == 1 && settings_equal(first, boot.active));
    assert(store_save(&port, &boot, second));
    Store newer = store_load(&port);
    assert(newer.slot == 1 && newer.generation == 2 && settings_equal(second, newer.active));
    ConfigPage saved = pages[1];
    for (unsigned bit = 0; bit < 1024; ++bit)
    {
        pages[1] = saved;
        pages[1].word[bit / 32] ^= 1U << (bit % 32);
        Store recovered = store_load(&port);
        assert(recovered.status == STORE_RECOVERED && settings_equal(recovered.active, first));
        assert(!store_save(&port, &recovered, second));
    }
    for (bytes = 0; bytes < 128; ++bytes)
    {
        pages[1] = (ConfigPage){0};
        assert(!store_save(&port, &boot, second));
        assert(settings_equal(store_load(&port).active, first));
    }
    bytes = 128;
    pages[1] = (ConfigPage){0};
    write_error = true;
    assert(!store_save(&port, &boot, second));
    write_error = false;
    pages[1] = pages[0];
    assert(store_load(&port).status == STORE_UNKNOWN);
    pages[1].word[2] = 4;
    pages[1].word[31] = 0xc22bee7aU;
    assert(store_load(&port).status == STORE_UNKNOWN);
    pages[0].word[2] = UINT32_MAX;
    pages[0].word[31] = 0xd46a4797U;
    pages[1].word[2] = 0;
    pages[1].word[31] = 0xc44a75daU;
    assert(store_load(&port).slot == 1 && store_load(&port).generation == 0);
    memset(pages, 0xff, sizeof pages);
    assert(store_load(&port).status == STORE_EMPTY);
}

static Runtime app = {.safety = {.state = SAFE_INHIBITED, .blocks = BLOCK_OUTPUT}};
static Cli cli;

static void command(const char *line, const char *expected)
{
    ConsoleRx rx = {0};
    Report r = {0};
    Imu imu = {0};
    while (*line)
        rx_push(&rx, *line++, false);
    rx_push(&rx, '\r', false);
    while (rx.tail != rx.head && !r.cursor)
        cli_step(&cli, &rx, &r, &imu, &app, 0);
    while (r.cursor)
        assert(*expected && *expected++ == report_next(&r));
    assert(!*expected);
}

static void session(void)
{
    cli.config.boot = store_load(&port);
    cli.config.pending = cli.config.boot.active;
    command("confirm", "error locked\r\n");
    command("save", "ok unchanged\r\n");
    command("set tau 10001", "error setting\r\n");
    command("set yaw 360", "error setting\r\n");
    command("set yaw 45", "error setting\r\n");
    command("set yaw -90", "error setting\r\n");
    command("set tau 0x10", "error setting\r\n");
    command("set tau 9999999", "error setting\r\n");
    command("set tau ", "error setting\r\n");
    command("set rx 1", "error setting\r\n");
    command("diff", "diff tau=0 yaw=0\r\n");
    command("set yaw 180", "ok staged\r\n");
    command("set tau 10000", "ok staged\r\n");
    command("get tau", "tau_us=10000\r\n");
    command("diff", "diff tau=1 yaw=1\r\n");
    command("defaults", "ok staged\r\n");
    command("diff", "diff tau=0 yaw=0\r\n");
    command("set tau 0", "ok staged\r\n");
    const char *prompt = "send confirm within 5s; save stops loop until reset\r\n";
    command("save", prompt);
    command("get yaw", "yaw_deg=0\r\n");
    command("confirm", "error locked\r\n");
    command("save", prompt);
    command("help\001", "error invalid\r\n");
    command("confirm", "error locked\r\n");
    command("save", prompt);
    app.safety.state = SAFE_ARMED;
    command("confirm", "error locked\r\n");
    command("save", "error locked\r\n");
    app.safety.state = SAFE_INHIBITED;
    app.safety.latched = FAULT_STALE;
    command("save", "error locked\r\n");
    app.safety.latched = 0;
    app.schedule.tick = UINT32_MAX - 100;
    command("save", prompt);
    app.schedule.tick += 5000;
    command("confirm", "error locked\r\n");
    command("save", prompt);
    app.schedule.tick += 4999;
    command("confirm", "");
    assert(cli.config.commit && settings_equal(cli.config.boot.active, settings_defaults()));
}

int main(void)
{
    assert(target_check(false, false, 0) == TARGET_OK);
    assert(target_check(true, false, 0) == TARGET_UNSUPPORTED);
    assert(target_check(true, true, 0) == TARGET_CONFLICT);
    assert(target_check(true, false, PAD_RX1) == TARGET_CONFLICT);
    assert(target_check(false, false, PAD_SPI1) == TARGET_CONFLICT);
    assert(target_check(false, false, 1) == TARGET_UNSUPPORTED);
    storage();
    session();
    puts("PASS: target, staging, interlock, wrap, 1024 bit flips and 128 truncated writes");
}
