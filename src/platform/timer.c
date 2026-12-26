/* SPDX-License-Identifier: GPL-3.0-only */
#include "timer.h"
#include "deadline.h"
#include "elbear.h"
#include "mik32_hal_scr1_timer.h"
#include "placement.h"
#include "runtime/scheduler.h"
#if CORE_CLI
#include "uart_irq.h"
ConsoleRx console_rx;
#endif

static LabDeadline schedule;
static volatile uint32_t published;

__attribute__((interrupt("machine"), section(".trap_text"), used)) void raw_trap_handler(void)
{
    uint32_t cause;
    __asm__ volatile("csrr %0, mcause" : "=r"(cause));
#if CORE_CLI
    if (cause == MCAUSE_MACHINE_EXTERNAL_INTERRUPT)
    {
        uart_receive();
        return;
    }
    entries = 0;
#endif
    if (cause != MCAUSE_MACHINE_TIMER_INTERRUPT)
        for (;;)
            __asm__ volatile("nop");
    uint32_t due = lab_release(&schedule, __HAL_SCR1_TIMER_GET_TIME(), TICK_US);
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);
    if (due)
        published = schedule.elapsed;
}

RAM_CODE uint32_t timer_now(void)
{
    return SCR1_TIMER->MTIME;
}

RAM_CODE uint32_t timer_tick(void)
{
    return published;
}

void timer_start(uint32_t origin)
{
    HAL_SCR1_Timer_Reset();
    __HAL_SCR1_TIMER_SET_DIVIDER(ELBEAR_BOARD_CPU_HZ / 1000000U - 1U);
    __HAL_SCR1_TIMER_SET_TIME(origin);
    schedule.next_us = (uint64_t)origin + TICK_US;
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);
    __HAL_SCR1_TIMER_ENABLE();
    uint32_t interrupts = MIE_MTIE;
#if CORE_CLI
    uart_start();
    interrupts |= MIE_MEIE;
#endif
    __asm__ volatile("csrw mie, %0" : : "r"(interrupts) : "memory");
    __asm__ volatile("csrsi mstatus, 8" ::: "memory");
}
