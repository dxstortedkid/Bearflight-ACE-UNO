/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "session.h"
#if CORE_CONFIG
#include "platform/placement.h"

RAM_CODE bool config_allowed(const ConfigSession *session, const Safety *safety)
{
    return store_writable(&session->boot) && settings_valid(session->pending) &&
           safety->state == SAFE_INHIBITED && !safety->latched && !safety->active &&
           !safety->grants && (safety->blocks & BLOCK_OUTPUT);
}

RAM_CODE static const char *prefix(const char *s, const char *key)
{
    while (*key)
        if (*s++ != *key++)
            return NULL;
    return s;
}

RAM_CODE static bool is(const char *line, const char *key)
{
    const char *tail = prefix(line, key);
    return tail && !*tail;
}

RAM_CODE static bool edit(Settings *pending, const char *args)
{
    Settings v = *pending;
    const char *p = prefix(args, "tau ");
    bool tau = p != NULL;
    if (!tau)
        p = prefix(args, "yaw ");
    if (!p || !*p)
        return false;
    uint32_t n = 0;
    for (; *p; ++p)
    {
        if (*p < '0' || *p > '9' || n > 1000)
            return false;
        n = n * 10U + (*p - '0');
    }
    if (tau)
        v.tau_us = n;
    else
        v.yaw_deg = n;
    if (!settings_valid(v))
        return false;
    *pending = v;
    return true;
}

/* The boot snapshot remains immutable until reset, including during edits. */
RAM_CODE void config_command(ConfigSession *s, const char *line, Report *r, const Runtime *app)
{
    bool confirm = s->confirming && app->schedule.tick - s->requested_at < 5000U;
    s->confirming = false;
    r->field = r->remaining = 0;
    uint32_t *v = r->values;
    const char *args;
    if (is(line, "target"))
        r->cursor = "target elbear-ace-uno rev=1.1.0 imu=mpu6500 spi=1 cs=D4 bmp_cs=D8 "
                    "usb=uart0 rx=off esc=off\r\n";
    else if (is(line, "config"))
    {
        r->cursor = "config schema=1 store=# generation=# writable=# tau=# yaw=# "
                    "pending_tau=# pending_yaw=#\r\n";
        v[0] = s->boot.status;
        v[1] = s->boot.generation;
        v[2] = store_writable(&s->boot);
        v[3] = s->boot.active.tau_us;
        v[4] = s->boot.active.yaw_deg;
        v[5] = s->pending.tau_us;
        v[6] = s->pending.yaw_deg;
    }
    else if (is(line, "get tau") || is(line, "get yaw"))
    {
        bool tau = line[4] == 't';
        r->cursor = tau ? "tau_us=#\r\n" : "yaw_deg=#\r\n";
        v[0] = tau ? s->pending.tau_us : s->pending.yaw_deg;
    }
    else if ((args = prefix(line, "set ")))
        r->cursor = edit(&s->pending, args) ? "ok staged\r\n" : "error setting\r\n";
    else if (is(line, "defaults"))
    {
        s->pending = settings_defaults();
        r->cursor = "ok staged\r\n";
    }
    else if (is(line, "diff"))
    {
        r->cursor = "diff tau=# yaw=#\r\n";
        v[0] = s->pending.tau_us != s->boot.active.tau_us;
        v[1] = s->pending.yaw_deg != s->boot.active.yaw_deg;
    }
    else if (is(line, "save"))
    {
        if (!config_allowed(s, &app->safety))
            r->cursor = "error locked\r\n";
        else if (settings_equal(s->boot.active, s->pending))
            r->cursor = "ok unchanged\r\n";
        else
        {
            s->confirming = true;
            s->requested_at = app->schedule.tick;
            r->cursor = "send confirm within 5s; save stops loop until reset\r\n";
        }
    }
    else if (is(line, "confirm"))
    {
        s->commit = confirm && config_allowed(s, &app->safety);
        r->cursor = s->commit ? NULL : "error locked\r\n";
    }
    else
        r->cursor = "error unknown\r\n";
}
#endif
