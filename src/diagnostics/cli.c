/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "cli.h"
#include "platform/placement.h"

typedef enum
{
    UNKNOWN,
    HELP,
    VERSION,
    STATUS,
    TASKS,
    HEALTH,
    FAULTS,
    SENSORS,
    RESOURCES
} Command;

RAM_CODE static Command lookup(const char *line)
{
    static const char *const names[] = {NULL,     "help",   "version", "status",   "tasks",
                                        "health", "faults", "sensors", "resources"};
    for (unsigned i = 1; i < sizeof(names) / sizeof(*names); ++i)
    {
        unsigned j = 0;
        while (line[j] && line[j] == names[i][j])
            ++j;
        if (!line[j] && !names[i][j])
            return (Command)i;
    }
    return UNKNOWN;
}

RAM_CODE static void respond(Command cmd, Report *r, const ConsoleRx *rx, const Imu *imu,
                             const Runtime *app, uint32_t static_bytes)
{
    const Scheduler *s = &app->schedule;
    const Safety *safety = &app->safety;
    uint32_t *v = r->values;
    r->field = r->remaining = 0;
    switch (cmd)
    {
    case HELP:
#if CORE_CONFIG
        r->cursor = "help status tasks health faults sensors resources version "
                    "target config get set defaults diff save confirm\r\n";
#else
        r->cursor = "help status tasks health faults sensors resources version\r\n";
#endif
        break;
    case VERSION:
        r->cursor =
            "version Bearflight Flight Core cli=1 board=elbear-ace-uno profile=" CORE_PROFILE
            "\r\n";
        break;
    case STATUS:
        r->cursor = "status tick=# state=# block=# valid=# load=# peak_us=# grants=# done=#\r\n";
        v[0] = s->tick;
        v[1] = safety->state;
        v[2] = safety->blocks;
        v[3] = imu_valid(imu);
        v[4] = s->load;
        v[5] = s->peak_us;
        v[6] = safety->grants;
        v[7] = safety->progress;
        break;
    case TASKS:
        r->cursor = "tasks tick=# checks=# health=# poll=# filter=# safe=# cli=# tx=# "
                    "defer=# skip=# over=# budget=# peak_us=#\r\n";
        v[0] = s->tick;
        v[1] = app->health.stats.runs;
        v[2] = app->health.stats.peak_us;
        v[3] = app->poll.stats.peak_us;
        v[4] = app->filter.stats.peak_us;
        v[5] = app->supervise.stats.peak_us;
        v[6] = app->background[SNAPSHOT].task.stats.peak_us;
        v[7] = app->background[TRANSMIT].task.stats.peak_us;
        v[8] = s->deferred;
        v[9] = s->skipped;
        v[10] = s->overruns;
        v[11] = s->violations;
        v[12] = s->peak_us;
        break;
    case HEALTH:
        r->cursor =
            "health phase=# gate=# valid=# reads=# steps=# expired=# faults=# rejected=#\r\n";
        v[0] = imu->phase;
        v[1] = imu->gate.state;
        v[2] = imu_valid(imu);
        v[3] = imu->reads;
        v[4] = imu->steps;
        v[5] = imu->expired;
        v[6] = imu->faults;
        v[7] = imu->rejected;
        break;
    case FAULTS:
        r->cursor = "faults state=# block=# active=# latch=# hist=# last=# grants=#\r\n";
        v[0] = safety->state;
        v[1] = safety->blocks;
        v[2] = safety->active;
        v[3] = safety->latched;
        v[4] = safety->history;
        v[5] = imu->last_error;
        v[6] = safety->grants;
        break;
    case SENSORS:
        r->cursor = "sensors valid=# dt=# ax=% ay=% az=% gx=% gy=% gz=% fx=% fy=% fz=%\r\n";
        v[0] = imu_valid(imu);
        v[1] = imu->dt;
        for (unsigned i = 0; i < 3; ++i)
        {
            v[2 + i] = imu->sample.accel[i];
            v[5 + i] = imu->sample.gyro[i];
            v[8 + i] = imu->filtered[i] / GYRO_SCALE;
        }
        break;
    case RESOURCES:
        r->cursor = "resources static_bytes=# sram_bytes=16384 rx_size=# rx_bytes=# "
                    "rx_drop=# rx_error=#\r\n";
        v[0] = static_bytes;
        v[1] = RX_CAPACITY;
        v[2] = rx->head;
        v[3] = rx->dropped;
        v[4] = rx->errors;
        break;
    default:
        r->cursor = "error unknown\r\n";
    }
}

RAM_CODE void cli_step(Cli *cli, ConsoleRx *rx, Report *reply, const Imu *imu, const Runtime *app,
                       uint32_t static_bytes)
{
    if (reply->cursor)
        return;
    for (unsigned i = 0; i < 16 && rx->head != rx->tail; ++i)
    {
        uint16_t data = rx_pop(rx);
        uint8_t c = data;
        if (data & RX_GAP)
            cli->invalid = true;
        if (c == '\r' || c == '\n')
        {
            if (!cli->length && !cli->invalid)
                continue;
            cli->line[cli->length] = 0;
            Command cmd = cli->invalid ? UNKNOWN : lookup(cli->line);
#if CORE_CONFIG
            if (cli->invalid || cmd != UNKNOWN)
                cli->config.confirming = false;
#endif
            if (cli->invalid)
                reply->cursor = "error invalid\r\n";
#if CORE_CONFIG
            else if (cmd == UNKNOWN)
                config_command(&cli->config, cli->line, reply, app);
#endif
            else
                respond(cmd, reply, rx, imu, app, static_bytes);
            cli->length = 0;
            cli->invalid = false;
            return;
        }
        if (c == '\b' || c == 127)
        {
            if (cli->length)
                --cli->length;
        }
        else if (c < 32 || c > 126 || cli->length == sizeof(cli->line) - 1)
            cli->invalid = true;
        else
            cli->line[cli->length++] = (char)c;
    }
}
