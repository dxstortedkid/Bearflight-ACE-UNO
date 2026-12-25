/* SPDX-License-Identifier: GPL-3.0-only */
#include "diagnostics/cli.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ConsoleRx rx = {.head = UINT32_MAX - 4, .tail = UINT32_MAX - 4};
static Cli cli;
static Report reply;
static Imu imu;
static Runtime app;

static void send(const char *text)
{
    while (*text)
        rx_push(&rx, *text++, false);
}

static void step(void)
{
    uint32_t tail = rx.tail;
    cli_step(&cli, &rx, &reply, &imu, &app, 4096);
    assert(rx.tail - tail <= 16);
}

static void expect(const char *text)
{
    while (!reply.cursor && rx.tail != rx.head)
        step();
    assert(reply.cursor);
    while (reply.cursor)
    {
        assert(*text && *text++ == report_next(&reply));
    }
    assert(!*text);
}

int main(void)
{
    app.schedule.tick = UINT32_MAX;
    send("statuX\bs\r\nfaults\n");
    step();
    uint32_t tail = rx.tail;
    app.schedule.tick = 0;
    step();
    assert(rx.tail == tail);
    expect("status tick=4294967295 state=0 block=0 valid=0 load=0 peak_us=0 grants=0 done=0\r\n");
    expect("faults state=0 block=0 active=0 latch=0 hist=0 last=0 grants=0\r\n");
    imu.sample.accel[0] = INT16_MIN;
    imu.sample.gyro[1] = INT16_MAX;
    imu.filtered[2] = -65;
    send("sensors\n");
    expect("sensors valid=0 dt=0 ax=-32768 ay=0 az=0 gx=0 gy=32767 gz=0 fx=0 fy=0 fz=-1\r\n");
    send("arm\nsave\nhelp now\n");
    for (unsigned i = 0; i < 3; ++i)
        expect("error unknown\r\n");
    send("1234567890123456\b\n");
    step();
    assert(!reply.cursor);
    expect("error invalid\r\n");
    send("he");
    rx_push(&rx, 0, true);
    send("lp\n");
    expect("error invalid\r\n");
    assert(rx.errors == 1);
    for (unsigned i = 0; i < RX_CAPACITY - 2; ++i)
        rx_push(&rx, '\n', false);
    send("he!");
    assert(rx.dropped == 1);
    for (unsigned i = 0; i < 4; ++i)
        step();
    send("lp\nhelp\r");
    expect("error invalid\r\n");
    expect("help status tasks health faults sensors resources version\r\n");
    for (unsigned i = 0; i < 256; ++i)
    {
        if (i == '\r' || i == '\n')
            continue;
        rx_push(&rx, i, false);
        send("\n");
        step();
        if (i == '\b' || i == 127)
            assert(!reply.cursor);
        else
            expect(i < 32 || i > 126 ? "error invalid\r\n" : "error unknown\r\n");
    }
    assert(rx.head == rx.tail && !cli.length && !cli.invalid);
    puts("PASS: bounded input, queue wrap, immutable replies, malformed lines and loss recovery");
}
