/* SPDX-License-Identifier: GPL-3.0-only */
#pragma once
#include "diagnostics/status.h"
#include "storage/store.h"

typedef struct
{
    Store boot;
    Settings pending;
    uint32_t requested_at;
    bool confirming, commit;
} ConfigSession;

bool config_allowed(const ConfigSession *session, const Safety *safety);
void config_command(ConfigSession *session, const char *line, Report *r, const Runtime *app);
