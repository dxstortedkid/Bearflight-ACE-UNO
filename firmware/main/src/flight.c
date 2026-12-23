/* SPDX-License-Identifier: GPL-3.0-only */
#include "app.h"
#include "hal/board.h"
#include "hal/timebase.h"
#include "uart.h"

/* Handle a stop before dispatching ordinary console commands. */
static RAM_FUNC void emergency_stop(App *app)
{
#if ACCEL_STORAGE
    app->pending_write = 0;
#endif
    app->acknowledge = false;
    fsm_estop(&app->fsm);
    esc_set_armed(&app->esc, false);
    ctrl_reset(&app->ctrl);
    uart_puts("\n[E-STOP] Motors CUT!\n");
}

static RAM_FUNC void wait_for_tick(App *app, uint32_t deadline)
{
    while ((int32_t)(time_us() - deadline) < 0)
    {
        rc_poll(&app->rc);
        uart_pump();
        char key;
        if (!uart_getc(&key))
            continue;
        if (key == ' ')
            emergency_stop(app);
        else
            console_handle(app, key);
    }
}

static RAM_FUNC void update_inputs(App *app)
{
    if (app->fsm.state == FSM_CALIBRATING)
        (void)gy91_cal_step_500hz(&app->imu);
    else if (app->fsm.state != FSM_ERROR)
    {
        bool valid = gy91_update_imu_500hz(&app->imu);
        if (app->capture.remaining)
            console_accel_step(app, valid);
    }

    rc_poll(&app->rc);
    rc_update_500hz(&app->rc, time_us());
    const GY91_t *imu = &app->imu;
    const RC_t *rc = &app->rc;
    uint16_t sw = rc->ch[RC_CH_ARM];
    ArmSwitch arm = ARM_UNKNOWN;
    if (rc->link_ok && sw <= RC_SW_LOW_US)
        arm = ARM_LOW;
    else if (rc->link_ok && sw >= RC_SW_HIGH_US)
        arm = ARM_HIGH;

    q16_t roll = q16_abs(imu->roll_deg);
    q16_t pitch = q16_abs(imu->pitch_deg);
    const FsmInputs inputs = {
        .cal_done = imu->cal_done,
        .cal_ok = imu->cal_ok,
        .imu_healthy =
            app->fsm.imu_detected && imu->cal_ok && imu->consec_spi_err < SAFE_MAX_CONSEC_SPI_ERR,
        .link_ok = rc->link_ok,
        .arm = arm,
        .throttle_low = rc->ch[RC_CH_THR] <= SAFE_ARM_THR_MAX_US,
        .level = roll <= SAFE_MAX_ARM_TILT_Q16 && pitch <= SAFE_MAX_ARM_TILT_Q16,
        .still = q16_abs(imu->gyr_dps[0]) <= SAFE_MAX_ARM_GYRO_Q16 &&
                 q16_abs(imu->gyr_dps[1]) <= SAFE_MAX_ARM_GYRO_Q16 &&
                 q16_abs(imu->gyr_dps[2]) <= SAFE_MAX_ARM_GYRO_Q16,
        .over_tilt = roll > SAFE_CRASH_ANGLE_Q16 || pitch > SAFE_CRASH_ANGLE_Q16,
        .acknowledge = app->acknowledge,
    };
    app->acknowledge = false;
    fsm_step_500hz(&app->fsm, &inputs);
}

static RAM_FUNC void update_control(App *app, bool armed, uint16_t motors[ESC_MOTORS])
{
    const RC_t *rc = &app->rc;
    esc_set_armed(&app->esc, armed);

    /* The disarmed controller still runs its reset path on every tick. */
    bool acro = false;
    uint16_t throttle = ESC_US_STOP;
    q16_t roll = 0, pitch = 0, yaw = 0;
    if (armed)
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
    if ((app->fsm.state == FSM_DISARMED || app->fsm.state == FSM_READY) &&
        tick % (2U * LOOP_FREQ_HZ) == LOOP_FREQ_HZ)
        esc_apply_dir_async(&app->esc);
    esc_write_500hz(&app->esc, motors);
    rc_poll(&app->rc);
}

static RAM_FUNC bool status_led(FlightState_t state, uint32_t tick)
{
    switch (state)
    {
    case FSM_ARMED:
        return true;
    case FSM_CALIBRATING:
        return tick % 100U < 50U;
    case FSM_FAILSAFE:
        return tick % 50U < 25U;
    case FSM_READY:
        return tick % 500U < 80U;
    case FSM_DISARMED:
        tick %= 500U;
        return tick < 50U || (tick >= 100U && tick < 150U);
    case FSM_ERROR:
        return tick % 500U < 400U;
    default:
        return false;
    }
}

static RAM_FUNC void background_step(App *app, uint32_t tick)
{
    if (app->fsm.state != FSM_CALIBRATING && app->fsm.state != FSM_ERROR && tick % 10U == 0)
    {
        gy91_update_baro_50hz(&app->imu);
        rc_poll(&app->rc);
    }
    if (!app->telemetry_paused && tick % TELEM_DIV_TICKS == 0)
        telemetry_print(app);
    board_led_write(status_led(app->fsm.state, tick));
}

RAM_FUNC void flight_run(App *app)
{
    uint32_t deadline = time_us();
    uint16_t motors[ESC_MOTORS] = {ESC_US_STOP, ESC_US_STOP, ESC_US_STOP, ESC_US_STOP};
    LoopStats *stats = &app->stats;
    for (uint32_t tick = 0;; ++tick)
    {
        wait_for_tick(app, deadline);
        uint32_t start = time_us();
        uint32_t cycles = cpu_cycles();
        if ((int32_t)(start - deadline) > (int32_t)LOOP_PERIOD_US)
        {
            deadline = start;
            ++stats->overruns;
        }
        deadline += LOOP_PERIOD_US;

        flight_step(app, tick, motors);
        stats->cycles = cpu_cycles() - cycles;
        stats->us = time_us() - start;
        if (stats->cycles > stats->max_cycles)
            stats->max_cycles = stats->cycles;
        if (stats->us > stats->max_us)
            stats->max_us = stats->us;

        background_step(app, tick);
        profile_record(&stats->profile, start, time_us(), deadline);
    }
}
