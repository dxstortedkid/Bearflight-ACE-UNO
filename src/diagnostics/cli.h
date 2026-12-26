/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "platform/console_rx.h"
#include "status.h"
#if CORE_CONFIG
#include "config/session.h"
#endif

typedef struct
{
    char line[16];
    unsigned length;
    bool invalid;
#if CORE_CONFIG
    ConfigSession config;
#endif
} Cli;

/* Consume a bounded prefix. Do not start a reply while TX owns the buffer. */
void cli_step(Cli *cli, ConsoleRx *rx, Report *reply, const Imu *imu, const Runtime *app,
              uint32_t static_bytes);
