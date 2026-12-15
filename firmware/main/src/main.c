/**
 * @file main.c
 * @brief Детерминированный суперцикл 500 Гц в SRAM на К1948ВК018 (ELBEAR ACE-UNO v1.1.0).
 */
#include "hw_regs.h"
#include "tune_cfg.h"
#include "uart.h"
#include "gy91.h"
#include "rc.h"
#include "fsm.h"
#include "ctrl.h"
#include "esc.h"

static GY91_t g_imu;
static RC_t   g_rc;
static FSM_t  g_fsm;
static Ctrl_t g_ctrl;
static ESC_t  g_esc;

static bool     g_bench_mode   = false;
static bool     g_bench_arm    = false;
static bool     g_bench_direct = false;
static uint8_t  g_bench_motor  = 0U;
static uint16_t g_bench_thr    = ESC_US_IDLE;

/* Профайлер цикла: микросекунды (SCR1_MTIME) и такты ядра (CSR mcycle 0xB00) */
static uint32_t g_loop_us       = 0U;
static uint32_t g_loop_max_us   = 0U;
static uint32_t g_loop_cyc      = 0U;
static uint32_t g_loop_max_cyc  = 0U;
static uint32_t g_loop_overruns = 0U;

static bool system_clock_init(void) {
    PM_CLK_APB_M_SET = (1UL << 0U) | (1UL << 3U) | (1UL << 7U);
    WU_CLOCKS_SYS   &= ~(1UL << 0U); /* Включить внешний кварц OSC32M (0 = ON) */

    bool osc32m_ready = false;
    for (volatile uint32_t i = 0U; i < 50000U; i++) {
        if (PM_FREQ_STATUS & PM_FREQ_OSC32M_M) {
            osc32m_ready = true;
            break;
        }
    }

    PM_DIV_AHB = 0UL; PM_DIV_APB_M = 0UL; PM_DIV_APB_P = 0UL;
    PM_AHB_MUX = osc32m_ready ? ((1UL << 2U) | 0x00UL) : ((1UL << 2U) | 0x01UL);

    PM_CLK_APB_P_SET = PM_CLK_GPIO2_M;
    SCR1_TIMER_CTRL = 0UL; SCR1_TIMER_DIV = 31UL; SCR1_MTIME = 0UL; SCR1_TIMER_CTRL = 1UL;

    PAD2_CFG     &= ~(0x03UL << (2U * PIN_LED_STATUS));
    GPIO2_DIR_OUT =  (1UL << PIN_LED_STATUS);

    return osc32m_ready;
}

static void print_motor_cfg(void) {
    uart_puts(CFG_PROPS_OUT ? "MAP [PROPS-OUT]: " : "MAP [PROPS-IN]: ");
    for (uint8_t m = 0U; m < ESC_MOTORS; m++) {
        rc_poll(&g_rc);
        uart_puts(esc_motor_name(m));
        uart_puts("->");
        uart_puts(esc_pin_name(g_esc.ch_map[m]));
        uart_puts(g_esc.motor_rev[m] ? "(REV) " : "(NRM) ");
    }
    uart_putc('\n');
}

static void print_help(void) {
    uart_puts("\n--- Commands (DISARMED) ---\n"); rc_poll(&g_rc);
    uart_puts(" [Space] E-STOP | [t] Bench ON/OFF | [a] Arm (bench) | [m] PID/Direct\n"); rc_poll(&g_rc);
    uart_puts(" [o] Select motor (ALL/M1..M4) | [v] Reverse selected motor (DShot 20/21)\n"); rc_poll(&g_rc);
    uart_puts(" [1..4,+/-] Thr | [p] DShot/PWM | [c] Cal GY-91 | [z] Zero | [b] Beep | [r] Reset\n"); rc_poll(&g_rc);
    uart_puts(" PRE: 01=IMU 02=RC 04=THR 08=TILT 10=GYRO 20=SW | FLT: 01=IMU 02=RC 04=CRASH 08=ESTOP\n"); rc_poll(&g_rc);
    print_motor_cfg();
}

static void handle_key(char c, uint32_t *next_tick) {
    bool disarmed = !fsm_is_armed(&g_fsm);
    switch (c) {
        case '?': case 'h': case 'H':
            if (disarmed) print_help();
            break;
        case 'r': case 'R':
            g_loop_max_us = g_loop_max_cyc = g_loop_overruns = 0U;
            g_imu.spi_errors = g_rc.bad_frames = g_rc.rx_errors = 0U;
            uart_puts("\n[STAT] Reset\n");
            break;
        case 't': case 'T':
            if (disarmed) {
                g_bench_mode      = !g_bench_mode;
                g_bench_arm       = false;
                g_bench_thr       = ESC_US_IDLE;
                g_bench_motor     = 0U;
                g_fsm.arm_lockout = false;
                uart_puts(g_bench_mode ? "\n[BENCH] Keyboard ON\n" : "\n[BENCH] RC ON\n");
            }
            break;
        case 'a': case 'A':
            if (g_bench_mode) {
                g_bench_thr = ESC_US_IDLE;
                g_bench_arm = !g_bench_arm;
                uart_puts(g_bench_arm ? "\n[BENCH] Arm req\n" : "\n[BENCH] Disarm\n");
            }
            break;
        case 'm': case 'M':
            if (g_bench_mode && disarmed) {
                g_bench_direct = !g_bench_direct;
                uart_puts(g_bench_direct ? "\n[BENCH] Direct\n" : "\n[BENCH] PID\n");
            }
            break;
        case 'o': case 'O':
            if (g_bench_mode && disarmed) {
                g_bench_direct = true;
                g_bench_motor  = (uint8_t)((g_bench_motor + 1U) % 5U);
                uart_puts("\n[BENCH] Motor: ");
                if (g_bench_motor == 0U) {
                    uart_puts("ALL\n");
                } else {
                    uint8_t idx = (uint8_t)(g_bench_motor - 1U);
                    uart_puts(esc_motor_name(idx));
                    uart_puts(" -> ");
                    uart_puts(esc_pin_name(g_esc.ch_map[idx]));
                    uart_puts(g_esc.motor_rev[idx] ? " [REV]\n" : " [NRM]\n");
                }
            }
            break;
        case 'v': case 'V':
            if (disarmed && (g_esc.protocol == ESC_PROTO_DSHOT300)) {
                if (g_bench_mode && (g_bench_motor >= 1U) && (g_bench_motor <= ESC_MOTORS)) {
                    uint8_t idx = (uint8_t)(g_bench_motor - 1U);
                    esc_toggle_dir(&g_esc, idx);
                    uart_puts("\n[ESC] ");
                    uart_puts(esc_motor_name(idx));
                    uart_puts(g_esc.motor_rev[idx] ? " -> REV (cmd 21)\n" : " -> NRM (cmd 20)\n");
                    print_motor_cfg();
                } else {
                    uart_puts("\n[ESC] Select single motor first: [t] then [o] (M1..M4)\n");
                }
            }
            break;
        case '1': if (g_bench_mode) g_bench_thr = ESC_US_IDLE;      break;
        case '2': if (g_bench_mode) g_bench_thr = 1250U;            break;
        case '3': if (g_bench_mode) g_bench_thr = 1500U;            break;
        case '4': if (g_bench_mode) g_bench_thr = ESC_US_MAX_PILOT; break;
        case '+': case '=': case 'w': case 'W':
            if (g_bench_mode) g_bench_thr = (g_bench_thr <= ESC_US_MAX_LIMIT - 25U) ? (uint16_t)(g_bench_thr + 25U) : ESC_US_MAX_LIMIT;
            break;
        case '-': case '_': case 's': case 'S':
            if (g_bench_mode) g_bench_thr = (g_bench_thr >= ESC_US_IDLE + 25U) ? (uint16_t)(g_bench_thr - 25U) : ESC_US_IDLE;
            break;
        case 'p': case 'P':
            if (disarmed) {
                ESC_Proto_t np = (ESC_Proto_t)(((uint32_t)g_esc.protocol + 1U) % ESC_PROTO_COUNT);
                uart_puts("\n[ESC] Reset 1.5s -> "); uart_puts(esc_proto_name(np)); uart_puts("...\n");
                uart_flush();
                esc_select_proto(&g_esc, np);
                rc_flush_rx(&g_rc);
                *next_tick = SCR1_MTIME;
                uart_puts("[ESC] Ready.\n");
            }
            break;
        case 'b': case 'B':
            if (disarmed) {
                esc_beep(&g_esc, DSHOT_CMD_BEEP3);
                rc_flush_rx(&g_rc);
                *next_tick = SCR1_MTIME;
            }
            break;
        case 'z': case 'Z':
            gy91_reset_zero(&g_imu);
            uart_puts("\n[GY91] Yaw & Alt = 0\n");
            break;
        case 'c': case 'C':
            if (disarmed && g_fsm.imu_ok) {
                gy91_cal_start(&g_imu);
                fsm_request_cal(&g_fsm);
                uart_puts("\n[GY91] Non-blocking cal started...\n");
            }
            break;
        default: break;
    }
}

static void print_telemetry(void) {
    rc_poll(&g_rc);
    uart_putc('['); uart_puts(fsm_state_name(g_fsm.state));
    if (g_bench_mode) uart_puts(g_bench_direct ? " B-DIR" : " B-PID");
    else              uart_puts(g_rc.acro_sw ? " ACRO" : " ANGL");
    uart_puts("] RC="); uart_puts(g_rc.link_ok ? "OK" : "NO");
    if (g_rc.link_ok) {
        uart_putc('('); uart_put_int(g_rc.ch[RC_CH_THR]);
        uart_putc(','); uart_put_int(g_rc.ch[RC_CH_ARM]);
        uart_putc(')');
    }
    rc_poll(&g_rc);
    uart_puts(" M="); uart_put_int(g_esc.current_us[0]);
    uart_putc(',');   uart_put_int(g_esc.current_us[1]);
    uart_putc(',');   uart_put_int(g_esc.current_us[2]);
    uart_putc(',');   uart_put_int(g_esc.current_us[3]);
    rc_poll(&g_rc);
    uart_puts(" | R="); uart_put_q16(g_imu.roll_deg);
    uart_puts(" P=");   uart_put_q16(g_imu.pitch_deg);
    uart_puts(" Y=");   uart_put_q16(g_imu.yaw_deg);
    uart_puts(" H=");   uart_put_int(g_imu.alt_cm);
    rc_poll(&g_rc);
    uart_puts(" L=");   uart_put_int((int32_t)g_loop_us);
    uart_putc('/');     uart_put_int((int32_t)g_loop_max_us);
    uart_puts("us C="); uart_put_int((int32_t)g_loop_cyc);
    uart_putc('/');     uart_put_int((int32_t)g_loop_max_cyc);
    rc_poll(&g_rc);
    if (g_loop_overruns) { uart_puts(" OVR="); uart_put_int((int32_t)g_loop_overruns); }
    if (g_rc.rx_errors)  { uart_puts(" RCE="); uart_put_int((int32_t)g_rc.rx_errors); }
    if (g_fsm.state == FSM_DISARMED && g_fsm.prearm_mask) {
        uart_puts(" PRE="); uart_put_hex8(g_fsm.prearm_mask);
    }
    if (g_fsm.fault_mask) {
        uart_puts(" FLT="); uart_put_hex8(g_fsm.fault_mask);
    }
    uart_putc('\n');
    rc_poll(&g_rc);
}

/* Весь горячий суперцикл 500 Гц исполняется из однотактной памяти SRAM */
RAM_FUNC static void flight_loop_run(void) {
    uint32_t next_tick = SCR1_MTIME;
    uint32_t tick      = 0U;
    uint16_t motors[ESC_MOTORS] = { ESC_US_STOP, ESC_US_STOP, ESC_US_STOP, ESC_US_STOP };

    while (1) {
        char ch;
        while ((int32_t)(SCR1_MTIME - next_tick) < 0) {
            rc_poll(&g_rc);
            uart_pump();
            if (uart_getc(&ch)) {
                if (ch == ' ') {
                    g_bench_arm  = false;
                    g_bench_mode = false;
                    fsm_estop(&g_fsm);
                    esc_set_armed(&g_esc, false);
                    ctrl_reset(&g_ctrl);
                    uart_puts("\n[E-STOP] Motors CUT!\n");
                } else {
                    handle_key(ch, &next_tick);
                }
            }
        }

        uint32_t t_start = SCR1_MTIME;
        uint32_t c_start = rd_mcycle();

        if ((int32_t)(t_start - next_tick) > (int32_t)LOOP_PERIOD_US) {
            next_tick = t_start;
            g_loop_overruns++;
        }
        next_tick += LOOP_PERIOD_US; /* 500.0 Гц */

        /* 1. Неблокирующая калибровка или рабочий опрос IMU (500 Гц, SRAM) */
        if (g_fsm.state == FSM_CALIBRATING) {
            (void)gy91_cal_step_500hz(&g_imu);
        } else {
            gy91_update_imu_500hz(&g_imu);
        }
        rc_poll(&g_rc);

        /* 2. Пульт i-BUS и конечный автомат безопасности */
        rc_update_500hz(&g_rc, SCR1_MTIME);
        if (g_bench_mode && g_rc.link_ok) {
            g_bench_mode = false;
            g_bench_arm  = false;
            fsm_force_disarm(&g_fsm);
            uart_puts("\n[RC] Link detected -> RC mode\n");
        }
        fsm_step_500hz(&g_fsm, &g_imu, &g_rc, g_bench_mode, g_bench_arm);

        bool armed = fsm_is_armed(&g_fsm);
        g_esc.slew_en = (g_bench_mode && g_bench_direct) ? ESC_SLEW_ENABLE_DEFAULT : false;
        esc_set_armed(&g_esc, armed);

        /* 3. Расчёт САУ (каскадный ПИД + микшер Quad-X) */
        if (!armed) {
            ctrl_step_500hz(&g_ctrl, false, false, ESC_US_STOP,
                            0, 0, 0, g_imu.roll_deg, g_imu.pitch_deg, g_imu.gyr_dps, motors);
        } else if (g_bench_mode && g_bench_direct) {
            for (uint32_t ch_i = 0U; ch_i < ESC_MOTORS; ch_i++) {
                motors[ch_i] = (g_bench_motor == 0U || g_bench_motor == (ch_i + 1U)) ? g_bench_thr : ESC_US_STOP;
            }
        } else {
            uint16_t thr = g_bench_mode ? g_bench_thr : g_rc.thr_us;
            bool acro    = g_bench_mode ? false       : g_rc.acro_sw;
            q16_t r_sp   = 0, p_sp = 0, y_sp = 0;
            if (!g_bench_mode) {
                q16_t scale = acro ? RC_MAX_ACRO_DPS_Q16 : RC_MAX_TILT_DEG_Q16;
                r_sp = q16_mul(g_rc.roll_norm,  scale);
                p_sp = q16_mul(g_rc.pitch_norm, scale);
                y_sp = q16_mul(g_rc.yaw_norm,   RC_MAX_YAW_DPS_Q16);
            }
            ctrl_step_500hz(&g_ctrl, true, acro, thr,
                            r_sp, p_sp, y_sp,
                            g_imu.roll_deg, g_imu.pitch_deg, g_imu.gyr_dps,
                            motors);
        }
        rc_poll(&g_rc);

        /* Раз в 2 с в DISARMED повторяем cmd 20/21 (если 4S LiPo подключили после USB) */
        if (!armed && (g_fsm.state != FSM_CALIBRATING) && ((tick % (LOOP_FREQ_HZ * 2U)) == LOOP_FREQ_HZ)) {
            esc_apply_dir_async(&g_esc);
        }

        /* 4. Выдача 4 каналов DShot300 / PWM 400 Гц (SRAM) */
        esc_write_500hz(&g_esc, motors);
        rc_poll(&g_rc);

        /* Замер критической части шага (IMU + RC + FSM + PID + ESC) */
        g_loop_cyc = rd_mcycle() - c_start;
        g_loop_us  = SCR1_MTIME - t_start;
        if (g_loop_cyc > g_loop_max_cyc) g_loop_max_cyc = g_loop_cyc;
        if (g_loop_us  > g_loop_max_us)  g_loop_max_us  = g_loop_us;

        /* 5. Фоновый барометр (50 Гц, только вне калибровки) */
        if ((g_fsm.state != FSM_CALIBRATING) && ((tick % 10U) == 0U)) {
            gy91_update_baro_50hz(&g_imu);
            rc_poll(&g_rc);
        }

        /* 6. Телеметрия в неблокирующий буфер UART0 */
        if ((tick % TELEM_DIV_TICKS) == 0U) print_telemetry();

        /* 7. Индикация состояния FSM на встроенном светодиоде (P2.7) */
        if (fsm_led_pattern(&g_fsm, tick)) GPIO2_SET_STATE = (1UL << PIN_LED_STATUS);
        else                               GPIO2_CLEAR     = (1UL << PIN_LED_STATUS);

        tick++;
    }
}

int main(void) {
    bool osc32m_ok = system_clock_init();
    uart_init(UART_BAUD_DIV);

    bool imu_ok = gy91_init(&g_imu);
    rc_init(&g_rc);
    ctrl_reset(&g_ctrl);
    esc_init(&g_esc, (CFG_ESC_PROTO_DEFAULT == 1) ? ESC_PROTO_PWM_400 : ESC_PROTO_DSHOT300);
    fsm_init(&g_fsm, imu_ok);

    uart_puts("\n=== MIK32 UAV Flight Stack v4.6 (500Hz SRAM Superloop) ===\n");
    uart_puts("CLK="); uart_puts(osc32m_ok ? "OSC32M" : "HSI32M");
    uart_puts(CFG_MPU_CS_ON_D8 ? " | MPU(D8)=" : " | MPU(D4)=");
    uart_put_hex8(g_imu.mpu_who_am_i);
    uart_puts(imu_ok ? "(OK)" : "(ERR)");
    uart_puts(" | BMP(D8)="); uart_put_hex8(g_imu.bmp_chip_id);
    uart_puts(g_imu.bmp_ok ? "(OK)" : "(OFF)");
    uart_puts(" | ESC="); uart_puts(esc_proto_name(g_esc.protocol));
    uart_puts(" | RC=iBUS(D7)\n");
    print_motor_cfg();
    uart_puts("Press [?] for commands/flags.\n");

    rc_flush_rx(&g_rc);
    flight_loop_run();
}