/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @brief Continuous IMU service for Elbear ACE UNO. No actuator interfaces.
 * @author dxstortedkid
 */
#include "deadline.h"
#include "elbear_clock.h"
#include "elbear_gy91.h"
#include "mik32_hal_scr1_timer.h"
#include "mik32_hal_usart.h"
#include "status.h"

#ifndef CORE_FAULT_TEST
#define CORE_FAULT_TEST 0
#endif

static LabDeadline schedule;
static volatile uint32_t published;
static uint32_t tick;
static Imu imu;
static Timing timing;
static Report report;

__attribute__((interrupt("machine"), section(".trap_text"), used)) void raw_trap_handler(void)
{
    uint32_t cause;
    __asm__ volatile("csrr %0, mcause" : "=r"(cause));
    if (cause != MCAUSE_MACHINE_TIMER_INTERRUPT)
        for (;;)
            __asm__ volatile("nop");
    uint32_t due = lab_release(&schedule, __HAL_SCR1_TIMER_GET_TIME(), PERIOD_US);
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);
    if (due)
        published = schedule.elapsed;
}

static uint32_t now(void)
{
    return SCR1_TIMER->MTIME;
}

#if CORE_FAULT_TEST
static uint32_t test_exchange(uint8_t *bytes, unsigned count)
{
    if (count == 16 && tick == 2480)
        return gy91_exchange_budget(bytes, count, 32U * 32U);
    uint32_t error = gy91_exchange(bytes, count);
    if (!error && count == 16 && tick >= 1480 && tick < 1520)
        bytes[1] &= ~1U;
    return error;
}
static const ImuPort port = {gy91_bus_init, test_exchange, now};
#else
static const ImuPort port = {gy91_bus_init, gy91_exchange, now};
#endif

static void console_init(void)
{
    USART_HandleTypeDef tx = {.Instance = UART_0, .transmitting = Enable};
    __HAL_PCC_PAD_CONFIG_CLK_ENABLE();
    __HAL_PCC_GPIO_0_CLK_ENABLE();
    HAL_USART_MspInit(&tx);
    UART_0->CONTROL1 = 0;
    UART_0->CONTROL2 = 0;
    UART_0->CONTROL3 = 0;
    UART_0->DIVIDER = (ELBEAR_BOARD_CPU_HZ + 57600U) / 115200U;
    UART_0->CONTROL1 = UART_CONTROL1_TE_M | UART_CONTROL1_UE_M;
}

int main(void)
{
    __asm__ volatile("csrci mstatus, 8" ::: "memory");
    elbear_clock_info_t clock = elbear_clock_read();
    if (clock.source != ELBEAR_CLOCK_OSC32M || clock.nominal_hz != ELBEAR_BOARD_CPU_HZ ||
        clock.ahb_div != 1 || clock.apb_p_div != 1 || clock.apb_m_div != 1)
        return 1;
    console_init();
    gy91_bus_init(); /* Hold both chip selects high during power-up. */
    uint32_t origin = CORE_FAULT_TEST ? 0U - 2000000U : 0U;
    imu.due = origin + 120000U;
    imu.phase = IMU_PROBE;
    HAL_SCR1_Timer_Reset();
    __HAL_SCR1_TIMER_SET_DIVIDER(ELBEAR_BOARD_CPU_HZ / 1000000U - 1U);
    __HAL_SCR1_TIMER_SET_TIME(origin);
    schedule.next_us = (uint64_t)origin + PERIOD_US;
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);
    __HAL_SCR1_TIMER_ENABLE();
    __asm__ volatile("csrw mie, %0" : : "r"(MIE_MTIE) : "memory");
    __asm__ volatile("csrsi mstatus, 8" ::: "memory");

    uint32_t last_report = 0;
    for (;;)
    {
        uint32_t count = lab_consume(&tick, published);
        if (!count)
            continue;
        timing.skipped += count - 1;
        uint32_t target = origin + tick * PERIOD_US;
        imu_service(&imu, &port, tick, target);
        if (tick - last_report >= 500)
        {
            last_report = tick;
            snapshot(&report, &imu, &timing, tick, CORE_FAULT_TEST);
        }
        if (report.cursor && (UART_0->FLAGS & UART_FLAGS_TXE_M))
            UART_0->TXDATA = (uint8_t)report_next(&report);
        uint32_t elapsed = now() - target;
        if (elapsed > timing.peak_us)
            timing.peak_us = elapsed;
        if (elapsed >= PERIOD_US)
            ++timing.overruns;
    }
}
