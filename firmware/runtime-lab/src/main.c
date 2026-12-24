/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief SCR1 machine timer and foreground dispatch experiment. No actuator interfaces.
 * @author dxstortedkid
 */
#include "deadline.h"
#include "elbear.h"
#include "elbear_clock.h"
#include "mik32_hal_scr1_timer.h"
#include "mik32_hal_usart.h"

_Static_assert(LAB_HZ == 500 || LAB_HZ == 1000, "Unsupported experiment rate");
enum
{
    PERIOD_US = 1000000U / LAB_HZ,
    WINDOW_TICKS = 2U * LAB_HZ,
    CYCLES_PER_US = ELBEAR_BOARD_CPU_HZ / 1000000U
};
/* The middle deadline is exactly the first low-word rollover. */
#define START_US ((UINT64_C(1) << 32) - 1000000U)

typedef enum
{
    BASELINE,
    BUSY_FOREGROUND,
    MASKED_TIMER
} Trial;

static LabDeadline schedule;
static volatile uint32_t published;
static volatile uint32_t trap_cause, trap_pc;
static struct
{
    uint32_t releases, early, max_late_us, max_body_cycles;
} irq;

static inline __attribute__((always_inline)) uint32_t cycles(void)
{
    uint32_t value;
    __asm__ volatile("csrr %0, mcycle" : "=r"(value)::"memory");
    return value;
}

static inline void disable_irq(void)
{
    __asm__ volatile("csrci mstatus, 8" ::: "memory");
}

static inline void enable_irq(void)
{
    __asm__ volatile("csrsi mstatus, 8" ::: "memory");
}

/* Replace the SDK weak raw entry. GCC saves the registers used by this leaf ISR. */
__attribute__((interrupt("machine"), section(".trap_text"), used)) void raw_trap_handler(void)
{
    uint32_t start = cycles();
    uint32_t cause;
    __asm__ volatile("csrr %0, mcause" : "=r"(cause));
    if (cause != MCAUSE_MACHINE_TIMER_INTERRUPT)
    {
        uint32_t pc;
        __asm__ volatile("csrr %0, mepc" : "=r"(pc));
        trap_cause = cause;
        trap_pc = pc;
        for (;;)
            __asm__ volatile("nop");
    }

    uint64_t now = __HAL_SCR1_TIMER_GET_TIME();
    uint64_t target = schedule.next_us;
    uint32_t due = lab_release(&schedule, now, PERIOD_US);
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);
    if (due)
    {
        ++irq.releases;
        uint32_t late = (uint32_t)(now - target);
        if (late > irq.max_late_us)
            irq.max_late_us = late;
        if (schedule.elapsed >= WINDOW_TICKS)
            __asm__ volatile("csrw mie, zero" ::: "memory");
        /* Sole live handoff: one aligned RV32 word, no shared multiword snapshot. */
        published = schedule.elapsed;
    }
    else
        ++irq.early;
    uint32_t body = cycles() - start;
    if (body > irq.max_body_cycles)
        irq.max_body_cycles = body;
}

/* The diagnostic port is TX-only. No reporting while the timer is armed. */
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

static void text(const char *s)
{
    while (*s)
    {
        uint32_t start = cycles();
        while (!(UART_0->FLAGS & UART_FLAGS_TXE_M))
            if (cycles() - start > ELBEAR_BOARD_CPU_HZ / 100U)
                return;
        UART_0->TXDATA = (uint8_t)*s++;
    }
}

static void field(const char *name, uint32_t value)
{
    char digits[11] = {0};
    char *p = digits + 10;
    do
    {
        *--p = (char)('0' + value % 10U);
        value /= 10U;
    } while (value);
    text(name);
    text(p);
}

static void run_window(Trial trial)
{
    HAL_SCR1_Timer_Reset();
    __HAL_SCR1_TIMER_SET_DIVIDER(CYCLES_PER_US - 1U);
    __HAL_SCR1_TIMER_SET_TIME(START_US);
    schedule = (LabDeadline){.next_us = START_US + PERIOD_US};
    published = 0;
    irq.releases = irq.early = irq.max_late_us = irq.max_body_cycles = 0;
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);

    uint32_t seen = 0, dispatches = 0, max_dispatch_us = 0;
    bool injected = false;
    uint32_t start = cycles();
    __HAL_SCR1_TIMER_ENABLE();
    __asm__ volatile("csrw mie, %0" : : "r"(MIE_MTIE) : "memory");
    enable_irq();
    while (seen < WINDOW_TICKS && cycles() - start < 3U * ELBEAR_BOARD_CPU_HZ)
    {
        if (!lab_consume(&seen, published))
            continue;
        ++dispatches;
        uint32_t target = (uint32_t)START_US + seen * PERIOD_US;
        uint32_t delay = SCR1_TIMER->MTIME - target;
        if (delay > max_dispatch_us)
            max_dispatch_us = delay;

        if (trial != BASELINE && !injected && seen >= LAB_HZ - 1U)
        {
            injected = true;
            if (trial == MASKED_TIMER)
                disable_irq();
            uint32_t pause = cycles();
            while (cycles() - pause < PERIOD_US * CYCLES_PER_US * 7U / 2U)
            {
            }
            if (trial == MASKED_TIMER)
                enable_irq();
        }
    }
    disable_irq();
    __asm__ volatile("csrw mie, zero" ::: "memory");
    __HAL_SCR1_TIMER_DISABLE();
    uint32_t span = cycles() - start;
    field("SCR1 source=", elbear_clock_read().source);
    field(" hz=", LAB_HZ);
    field(" trial=", trial);
    field(" periods=", published);
    field(" irq=", irq.releases);
    field(" early=", irq.early);
    field(" dispatch=", dispatches);
    field(" irq_late_us=", irq.max_late_us);
    field(" dispatch_late_us=", max_dispatch_us);
    field(" body_cycles=", irq.max_body_cycles);
    field(" span_cycles=", span);
    field(" timeout=", seen < WINDOW_TICKS);
    text("\r\n");
    uint32_t drain = cycles();
    while (!(UART_0->FLAGS & UART_FLAGS_TC_M) && cycles() - drain < ELBEAR_BOARD_CPU_HZ / 100U)
    {
    }
}

int main(void)
{
    disable_irq();
    elbear_clock_info_t clock = elbear_clock_read();
    if (clock.nominal_hz != ELBEAR_BOARD_CPU_HZ || clock.ahb_div != 1 || clock.apb_p_div != 1 ||
        clock.apb_m_div != 1)
        return 1;
    console_init();
    for (;;)
    {
        run_window(BASELINE);
        run_window(BUSY_FOREGROUND);
        run_window(MASKED_TIMER);
    }
}
