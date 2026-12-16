/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "uart.h"

/* Handle a stop before dispatching ordinary console commands. */
static RAM_FUNC void emergency_stop(App *app)
{
    app->bench.arm_requested = false;
    app->bench.enabled = false;
    fsm_estop(&app->fsm);
    esc_set_armed(&app->esc, false);
    ctrl_reset(&app->ctrl);
    uart_puts("\n[E-STOP] Motors CUT!\n");
}

static RAM_FUNC void wait_for_tick(App *app, uint32_t *deadline)
{
    while ((int32_t)(SCR1_MTIME - *deadline) < 0)
    {
        rc_poll(&app->rc);
        uart_pump();
        char key;
        if (!uart_getc(&key))
            continue;
        if (key == ' ')
            emergency_stop(app);
        else if (console_handle(app, key) == RESYNC_DEADLINE)
            *deadline = SCR1_MTIME;
    }
}

static RAM_FUNC void update_inputs(App *app)
{
    if (app->fsm.state == FSM_CALIBRATING)
        (void)gy91_cal_step_500hz(&app->imu);
    else
        gy91_update_imu_500hz(&app->imu);

    rc_poll(&app->rc);
    rc_update_500hz(&app->rc, SCR1_MTIME);
    if (app->bench.enabled && app->rc.link_ok)
    {
        app->bench.enabled = false;
        app->bench.arm_requested = false;
        fsm_force_disarm(&app->fsm);
        uart_puts("\n[RC] Link detected -> RC mode\n");
    }
    fsm_step_500hz(&app->fsm, &app->imu, &app->rc, app->bench.enabled, app->bench.arm_requested);
}

static RAM_FUNC void update_control(App *app, bool armed, uint16_t motors[ESC_MOTORS])
{
    const Bench *bench = &app->bench;
    const RC_t *rc = &app->rc;
    bool direct = bench->enabled && bench->direct;
    app->esc.slew_en = direct && ESC_SLEW_ENABLE_DEFAULT;
    esc_set_armed(&app->esc, armed);

    if (armed && direct)
    {
        for (unsigned i = 0; i < ESC_MOTORS; ++i)
        {
            bool selected = bench->motor == 0 || bench->motor == i + 1U;
            motors[i] = selected ? bench->throttle_us : ESC_US_STOP;
        }
        return;
    }

    /* The disarmed controller still runs its reset path on every tick. */
    bool acro = false;
    uint16_t throttle = ESC_US_STOP;
    q16_t roll = 0, pitch = 0, yaw = 0;
    if (armed && bench->enabled)
        throttle = bench->throttle_us;
    else if (armed)
    {
        throttle = rc->thr_us;
        acro = rc->acro_sw;
        q16_t scale = acro ? RC_MAX_ACRO_DPS_Q16 : RC_MAX_TILT_DEG_Q16;
        roll = q16_mul(rc->roll_norm, scale);
        pitch = q16_mul(rc->pitch_norm, scale);
        yaw = q16_mul(rc->yaw_norm, RC_MAX_YAW_DPS_Q16);
    }
    ctrl_step_500hz(&app->ctrl, armed, acro, throttle, roll, pitch, yaw, app->imu.roll_deg,
                    app->imu.pitch_deg, app->imu.gyr_dps, motors);
}

static RAM_FUNC void flight_step(App *app, uint32_t tick, uint16_t motors[ESC_MOTORS])
{
    update_inputs(app);
    bool armed = fsm_is_armed(&app->fsm);
    update_control(app, armed, motors);
    rc_poll(&app->rc);

    /* Repeat at odd seconds for ESCs powered after the board. */
    if (!armed && app->fsm.state != FSM_CALIBRATING && tick % (2U * LOOP_FREQ_HZ) == LOOP_FREQ_HZ)
        esc_apply_dir_async(&app->esc);
    esc_write_500hz(&app->esc, motors);
    rc_poll(&app->rc);
}

static RAM_FUNC void background_step(App *app, uint32_t tick)
{
    if (app->fsm.state != FSM_CALIBRATING && tick % 10U == 0)
    {
        gy91_update_baro_50hz(&app->imu);
        rc_poll(&app->rc);
    }
    if (tick % TELEM_DIV_TICKS == 0)
        telemetry_print(app);
    if (fsm_led_pattern(&app->fsm, tick))
        GPIO2_SET_STATE = 1UL << PIN_LED_STATUS;
    else
        GPIO2_CLEAR = 1UL << PIN_LED_STATUS;
}

RAM_FUNC void flight_run(App *app)
{
    uint32_t deadline = SCR1_MTIME;
    uint16_t motors[ESC_MOTORS] = {ESC_US_STOP, ESC_US_STOP, ESC_US_STOP, ESC_US_STOP};
    LoopStats *stats = &app->stats;
    for (uint32_t tick = 0;; ++tick)
    {
        wait_for_tick(app, &deadline);
        uint32_t start = SCR1_MTIME;
        uint32_t cycles = rd_mcycle();
        if ((int32_t)(start - deadline) > (int32_t)LOOP_PERIOD_US)
        {
            deadline = start;
            ++stats->overruns;
        }
        deadline += LOOP_PERIOD_US;

        flight_step(app, tick, motors);
        stats->cycles = rd_mcycle() - cycles;
        stats->us = SCR1_MTIME - start;
        if (stats->cycles > stats->max_cycles)
            stats->max_cycles = stats->cycles;
        if (stats->us > stats->max_us)
            stats->max_us = stats->us;

        background_step(app, tick);
    }
}
