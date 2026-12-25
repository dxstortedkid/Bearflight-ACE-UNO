/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "runtime/scheduler.h"

enum
{
    SNAPSHOT,
    TRANSMIT,
    BACKGROUND_COUNT
};

typedef struct
{
    Scheduler schedule;
    Task health, poll, filter;
    Background background[BACKGROUND_COUNT];
} Runtime;
