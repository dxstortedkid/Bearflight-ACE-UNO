/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @brief Cooperative foreground for Elbear ACE UNO. No actuator interfaces.
 * @author dxstortedkid
 */
#include "app.h"
#include "board/elbear_core.h"
#include "diagnostics/status.h"
#include "platform/placement.h"
#include "platform/timer.h"
#if CORE_CLI
#include "diagnostics/cli.h"
#endif

#ifndef CORE_FAULT_TEST
#define CORE_FAULT_TEST 0
#endif
#ifndef CORE_LOAD_TEST
#define CORE_LOAD_TEST 0
#endif
_Static_assert(!(CORE_FAULT_TEST && CORE_LOAD_TEST), "Select one fixture");

static Imu imu;
static Report report;
static Runtime app;
static bool sample_ready;
static uint32_t previous_expired, previous_rejected, previous_violations;
#if CORE_CONFIG
_Static_assert(CORE_CLI && !CORE_LOAD_TEST && !CORE_FAULT_TEST, "Dedicated maintenance image");
static Cli cli;

/* EEPROM operations can span multiple releases. Leave the loop permanently
 * before the first erase and require reset even after verification failure. */
static void maintenance(void)
{
    __asm__ volatile("csrci mstatus, 8" ::: "memory");
    bool ok = config_allowed(&cli.config, &app.safety) &&
              store_save(&eeprom_port, &cli.config.boot, cli.config.pending);
    const char *message = ok ? "saved verified; reset\r\n" : "save failed; reset\r\n";
    while (*message)
    {
        uint32_t start = cycles();
        while (!console_ready() && cycles() - start < 32000U)
        {
        }
        if (!console_ready())
            break;
        console_write(*message++);
    }
    for (;;)
        __asm__ volatile("nop");
}
#endif

#if CORE_FAULT_TEST
static uint32_t test_exchange(uint8_t *bytes, unsigned count)
{
    uint32_t tick = app.schedule.tick;
    if (count == 16 && tick == 2480)
        return gy91_exchange_budget(bytes, count, 32U * 32U);
    uint32_t error = gy91_exchange(bytes, count);
    if (!error && count == 16 && tick >= 1480 && tick < 1520)
        bytes[1] &= ~1U;
    return error;
}
static const ImuPort port = {gy91_bus_init, test_exchange, timer_now};
#else
static const ImuPort port = {gy91_bus_init, gy91_exchange, timer_now};
#endif

static void health(void)
{
    imu_supervise(&imu, timer_now());
}

static void poll(void)
{
    sample_ready = imu_poll(&imu, &port, app.schedule.tick, app.schedule.target, TICK_US);
}

static void filter(void)
{
    imu_filter(&imu);
    sample_ready = false;
}

RAM_CODE static void supervise(void)
{
    const Scheduler *s = &app.schedule;
    uint32_t faults = 0;
    if (imu.gate.state == OBS_EXPIRED || imu.expired != previous_expired)
        faults |= FAULT_STALE;
    if (imu.gate.state == OBS_FAULT)
        faults |= FAULT_BUS;
    if (imu.rejected != previous_rejected)
        faults |= FAULT_SAMPLE;
    if (s->violations != previous_violations)
        faults |= FAULT_BUDGET;
    uint32_t dispatches = s->tick - s->skipped;
    if (app.health.stats.runs != dispatches || app.poll.stats.runs != dispatches || sample_ready ||
        app.filter.stats.runs != imu.seeds + imu.steps)
        faults |= FAULT_PROGRESS;
    previous_expired = imu.expired;
    previous_rejected = imu.rejected;

    /* No receiver, calibration or output authority is installed on the bench. */
    SafetyInput in = {.tick = s->tick,
                      .target = s->target,
                      .now = timer_now(),
                      .sample_time = imu.gate.last,
                      .imu_valid = imu_valid(&imu),
                      .faults = faults};
    safety_update(&app.safety, &in);
    in.now = timer_now();
    if (safety_permit(&app.safety, &in, app.safety.generation))
        ++app.safety.grants;
}

static void capture(void)
{
#if CORE_CLI
#if !CORE_CONFIG
    static Cli cli;
#endif
    extern char _end[], __RAM_TEXT_START__[];
    cli_step(&cli, &console_rx, &report, &imu, &app,
             (uintptr_t)_end - (uintptr_t)__RAM_TEXT_START__);
#else
    snapshot(&report, &imu, &app, CORE_FAULT_TEST + 2 * CORE_LOAD_TEST);
#endif
}

static void transmit(void)
{
    if (console_ready())
        console_write(report_next(&report));
}

/* Initial bench allowances in microseconds, including callback overhead. */
#if CORE_CLI
enum
{
    CAPTURE_US = 240,
    REPORT_PERIOD = 0
};
#else
enum
{
    CAPTURE_US = 200,
    REPORT_PERIOD = 500
};
#endif

static Runtime app = {.health = {.run = health, .budget_us = 60},
                      .poll = {.run = poll, .budget_us = 600},
                      .filter = {.run = filter, .budget_us = 100},
                      .supervise = {.run = supervise, .budget_us = 140},
                      .background = {
                          [SNAPSHOT] = {.task = {.run = capture, .budget_us = CAPTURE_US},
                                        .period = REPORT_PERIOD,
                                        .due = REPORT_PERIOD},
                          [TRANSMIT] = {.task = {.run = transmit, .budget_us = 120}},
                      }};

static void dispatch(Scheduler *s)
{
#if CORE_CONFIG
    if (cli.config.confirming && s->tick - cli.config.requested_at >= 5000U)
        cli.config.confirming = false;
#endif
    task_run(s, &app.health, timer_now);
    task_run(s, &app.poll, timer_now);
    if (sample_ready)
        task_run(s, &app.filter, timer_now);
    task_run(s, &app.supervise, timer_now);

    if (report.cursor)
        task_request(&app.background[TRANSMIT], s->tick);
#if CORE_CLI
    else if (console_rx.head != console_rx.tail)
        task_request(&app.background[SNAPSHOT], s->tick);
#endif
#if CORE_LOAD_TEST
    /* Two consecutive tight releases per report. No interrupt masking. */
    if (s->tick > 500 && (s->tick % 500 == 100 || s->tick % 500 == 101))
    {
        uint32_t start = cycles();
        while (timer_now() - s->target < 800 && cycles() - start < 800U * 32U)
        {
        }
    }
#endif
    uint32_t limit = TICK_US;
    if (imu.phase == IMU_STREAM && (imu.gate.state == OBS_WAIT || imu.gate.state == OBS_LIVE))
    {
        uint32_t expiry = imu.gate.last + STALE_US - s->target;
        if (expiry < limit)
            limit = expiry;
    }
    schedule_background(s, app.background, BACKGROUND_COUNT, limit, timer_now);
    uint32_t faults = 0;
    if (s->violations != previous_violations)
        faults |= FAULT_BUDGET;
    previous_violations = s->violations;
    if (app.supervise.stats.runs != s->tick - s->skipped)
        faults |= FAULT_PROGRESS;
    uint32_t finish = timer_now();
    if (finish - s->target >= TICK_US)
        faults |= FAULT_DEADLINE;
    schedule_end(s, finish);
    safety_finish(&app.safety, s->tick, faults);
}

int main(void)
{
    if (!board_init())
        return 1;
#if CORE_CONFIG
    cli.config.boot = store_load(&eeprom_port);
    cli.config.pending = cli.config.boot.active;
    imu.settings = cli.config.boot.active;
#endif
    uint32_t origin = CORE_FAULT_TEST ? 0U - 2000000U : 0U;
    imu.due = origin + 120000U;
    imu.phase = IMU_PROBE;
    timer_start(origin);
    for (;;)
    {
        uint32_t tick = timer_tick();
        if (tick != app.schedule.tick &&
            schedule_begin(&app.schedule, tick, origin + tick * TICK_US, timer_now()))
            dispatch(&app.schedule);
#if CORE_CONFIG
        if (cli.config.commit)
            maintenance();
#endif
    }
}
