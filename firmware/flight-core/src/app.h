/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "runtime/scheduler.h"
#include "safety/supervisor.h"

enum
{
    SNAPSHOT,
    TRANSMIT,
    BACKGROUND_COUNT
};

typedef struct
{
    Scheduler schedule;
    Task health, poll, filter, supervise;
    Safety safety;
    Background background[BACKGROUND_COUNT];
} Runtime;
