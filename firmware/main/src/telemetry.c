/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "uart.h"

void profile_print(const App *app)
{
    const TickProfile *p = &app->stats.profile;
    uart_puts("\n[PROFILE] n=");
    uart_put_int(p->samples);
    uart_puts(" work_us=");
    uart_put_int(p->min_work);
    uart_putc('/');
    uart_put_int(p->samples ? p->total_work / p->samples : 0);
    uart_putc('/');
    uart_put_int(p->max_work);
    uart_puts(" period_us=");
    uart_put_int(p->min_period);
    uart_putc('/');
    uart_put_int(p->max_period);
    uart_puts(" critical_max_us=");
    uart_put_int(app->stats.max_us);
    uart_puts(" late=");
    uart_put_int(p->late);
    uart_puts(" overruns=");
    uart_put_int(app->stats.overruns);
    uart_puts(" spi_errors=");
    uart_put_int(app->imu.spi_errors);
    uart_puts(" imu_us=");
    uart_put_int(app->imu.imu_step_us);
    uart_puts(" spi_us=");
    uart_put_int(app->imu.spi_imu_us);
    uart_putc('\n');
}

/* Preserve the v4.6 wire format and service i-BUS between groups of fields. */
RAM_FUNC void telemetry_print(App *app)
{
    RC_t *rc = &app->rc;
    const LoopStats *stats = &app->stats;
    rc_poll(rc);
    uart_putc('[');
    uart_puts(fsm_state_name(app->fsm.state));
    uart_puts(rc->acro_sw ? " ACRO" : " ANGL");
    uart_puts("] RC=");
    uart_puts(!rc_enabled() ? "OFF" : rc->link_ok ? "OK" : "NO");
    if (rc->link_ok)
    {
        uart_putc('(');
        uart_put_int(rc->ch[RC_CH_THR]);
        uart_putc(',');
        uart_put_int(rc->ch[RC_CH_ARM]);
        uart_putc(')');
    }

    rc_poll(rc);
    uart_puts(" M=");
    for (unsigned i = 0; i < ESC_MOTORS; ++i)
    {
        if (i)
            uart_putc(',');
        uart_put_int(app->esc.current_us[i]);
    }

    rc_poll(rc);
    uart_puts(" | R=");
    uart_put_q16(app->imu.roll_deg);
    uart_puts(" P=");
    uart_put_q16(app->imu.pitch_deg);
    uart_puts(" Y=");
    uart_put_q16(app->imu.yaw_deg);
    uart_puts(" H=");
    uart_put_int(app->imu.alt_cm);

    rc_poll(rc);
    uart_puts(" L=");
    uart_put_int(stats->us);
    uart_putc('/');
    uart_put_int(stats->max_us);
    uart_puts("us C=");
    uart_put_int(stats->cycles);
    uart_putc('/');
    uart_put_int(stats->max_cycles);

    rc_poll(rc);
    if (stats->overruns)
    {
        uart_puts(" OVR=");
        uart_put_int(stats->overruns);
    }
    if (rc->rx_errors)
    {
        uart_puts(" RCE=");
        uart_put_int(rc->rx_errors);
    }
    if (app->fsm.state == FSM_DISARMED && app->fsm.prearm_mask)
    {
        uart_puts(" PRE=");
        uart_put_hex8(app->fsm.prearm_mask);
    }
    if (app->fsm.fault_mask)
    {
        uart_puts(" FLT=");
        uart_put_hex8(app->fsm.fault_mask);
    }
    if (app->fsm.last_fault)
    {
        uart_puts(" LAST=");
        uart_put_hex8(app->fsm.last_fault);
    }
    uart_putc('\n');
    rc_poll(rc);
}
