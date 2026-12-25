/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file main.c
 * @brief SCR1 machine timer and foreground dispatch experiment. No actuator interfaces.
 * @author dxstortedkid
 */
#include "deadline.h"
#include "elbear.h"
#include "elbear_clock.h"
#include "mik32_cycles.h"
#include "mik32_hal_scr1_timer.h"
#include "mik32_hal_usart.h"
#if LAB_EPIC
#include "elbear_pins.h"
#include "epic_lab.h"
#endif

#ifndef LAB_FRESH
#define LAB_FRESH 0
#endif
_Static_assert(LAB_HZ == 500 || LAB_HZ == 1000 || (LAB_HZ == 2000 && LAB_FRESH),
               "Unsupported experiment rate");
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
#if LAB_EPIC
    UART_ONCE,
    UART_HELD
#elif LAB_FRESH
    SILENCE,
    RECOVERY
#elif LAB_WORK
    MEDIUM,
    HEAVY
#else
    BUSY_FOREGROUND,
    MASKED_TIMER
#endif
} Trial;

static LabDeadline schedule;
static volatile uint32_t published;
static volatile uint32_t trap_cause, trap_pc;
#if LAB_JITTER
static uint32_t stamps[WINDOW_TICKS];
#endif
static struct
{
    uint32_t releases, early, max_late_us, max_body_cycles;
} irq;

static inline void disable_irq(void)
{
    __asm__ volatile("csrci mstatus, 8" ::: "memory");
}

static inline void enable_irq(void)
{
    __asm__ volatile("csrsi mstatus, 8" ::: "memory");
}

#if LAB_EPIC
static LabEpic external;
static uint32_t mux_shadow;
static uint32_t max_external_cycles;
static bool external_stopped;

static void external_init(void)
{
    _Static_assert(ELBEAR_D2_PORT == GPIO_0 && ELBEAR_D2_PIN == GPIO_PIN_10, "D2 route");
    __HAL_PCC_EPIC_CLK_ENABLE();
    __HAL_PCC_GPIO_IRQ_CLK_ENABLE();
    /* This standalone experiment owns the interrupt controller. */
    EPIC->MASK_LEVEL_CLEAR = UINT32_MAX;
    EPIC->MASK_EDGE_CLEAR = UINT32_MAX;
    GPIO_IRQ->ENABLE_CLEAR = 0xffU;
    GPIO_InitTypeDef input = {
        .Pin = ELBEAR_D2_PIN, .Mode = HAL_GPIO_MODE_GPIO_INPUT, .Pull = HAL_GPIO_PULL_DOWN};
    HAL_GPIO_Init(ELBEAR_D2_PORT, &input);
    lab_route(&mux_shadow, LAB_D2_LINE, 1);
    GPIO_IRQ->LINE_MUX = mux_shadow;
    GPIO_IRQ->ANY_EDGE_CLEAR = LAB_D2;
    GPIO_IRQ->LEVEL_SET = LAB_D2;
    GPIO_IRQ->EDGE = LAB_D2;
}

static void external_start(Trial trial)
{
    external = (LabEpic){.enabled = LAB_SOURCES, .hold_tx = trial == UART_HELD};
    max_external_cycles = 0;
    external_stopped = false;
    GPIO_IRQ->CLEAR = LAB_D2;
    EPIC->CLEAR = LAB_SOURCES;
    GPIO_IRQ->ENABLE_SET = LAB_D2;
    EPIC->MASK_LEVEL_SET = LAB_SOURCES;
    if (trial != BASELINE)
        UART_0->CONTROL1 |= UART_CONTROL1_TXEIE_M;
}

static void external_stop(void)
{
    EPIC->MASK_LEVEL_CLEAR = LAB_SOURCES;
    UART_0->CONTROL1 &= ~UART_CONTROL1_TXEIE_M;
    GPIO_IRQ->ENABLE_CLEAR = LAB_D2;
    GPIO_IRQ->CLEAR = LAB_D2;
    EPIC->CLEAR = LAB_SOURCES;
}
#endif

/* Replace the SDK weak raw entry. GCC saves the registers used by this leaf ISR. */
__attribute__((interrupt("machine"), section(".trap_text"), used)) void raw_trap_handler(void)
{
    uint32_t start = cycles();
    uint32_t cause;
    __asm__ volatile("csrr %0, mcause" : "=r"(cause));
#if LAB_EPIC
    if (cause == MCAUSE_MACHINE_EXTERNAL_INTERRUPT)
    {
        if (!lab_dispatch(&external, EPIC, GPIO_IRQ, UART_0))
        {
            __asm__ volatile("csrc mie, %0" : : "r"(MIE_MEIE) : "memory");
            external_stopped = true;
        }
        uint32_t duration = cycles() - start;
        if (duration > max_external_cycles)
            max_external_cycles = duration;
        return;
    }
#endif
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

#if LAB_PROBE || LAB_IMU
#include "elbear_gy91.h"
#if LAB_DMA
#include "elbear_gy91_dma.h"
#endif
#include "mpu6500.h"
#endif
#if LAB_WORK
#include "work.h"
#endif
#if LAB_FRESH
#include "fresh_lab.h"
#endif
#if LAB_MATH && !LAB_BUDGET
#include "math_lab.h"
#endif

static void run_window(Trial trial)
{
#if LAB_FRESH
    fresh_start();
#endif
#if LAB_WORK
    work_start(trial);
#endif
#if LAB_DMA
    dma_lab_prepare(trial);
#endif
    HAL_SCR1_Timer_Reset();
    __HAL_SCR1_TIMER_SET_DIVIDER(CYCLES_PER_US - 1U);
    __HAL_SCR1_TIMER_SET_TIME(START_US);
    schedule = (LabDeadline){.next_us = START_US + PERIOD_US};
    published = 0;
    irq.releases = irq.early = irq.max_late_us = irq.max_body_cycles = 0;
    __HAL_SCR1_TIMER_SET_CMP(schedule.next_us);

    uint32_t seen = 0, dispatches = 0, max_dispatch_us = 0;
#if LAB_EPIC
    external_start(trial);
    const uint32_t interrupts = MIE_MTIE | MIE_MEIE;
#elif LAB_WORK || LAB_FRESH
    const uint32_t interrupts = MIE_MTIE;
#else
    bool injected = false;
    const uint32_t interrupts = MIE_MTIE;
#endif
    uint32_t start = cycles();
    __HAL_SCR1_TIMER_ENABLE();
    __asm__ volatile("csrw mie, %0" : : "r"(interrupts) : "memory");
    enable_irq();
    while (seen < WINDOW_TICKS && cycles() - start < 3U * ELBEAR_BOARD_CPU_HZ)
    {
        if (!lab_consume(&seen, published))
            continue;
#if LAB_JITTER
        /* Each consumption advances seen by at least one, up to WINDOW_TICKS dispatches. */
        stamps[dispatches] = cycles();
#endif
        ++dispatches;
        uint32_t target = (uint32_t)START_US + seen * PERIOD_US;
        uint32_t delay = SCR1_TIMER->MTIME - target;
        if (delay > max_dispatch_us)
            max_dispatch_us = delay;

#if LAB_EPIC
        disable_irq();
        lab_progress(&external);
        enable_irq();
#elif LAB_FRESH
        fresh_step(trial, seen, target);
#elif LAB_WORK
        work_step(target);
#else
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
#endif
    }
    disable_irq();
    __asm__ volatile("csrw mie, zero" ::: "memory");
    __HAL_SCR1_TIMER_DISABLE();
    uint32_t span = cycles() - start;
#if LAB_EPIC
    external_stop();
    field("EPIC source=", elbear_clock_read().source);
    field(" ext=", external.entries);
    field(" peak=", external.peak);
    field(" empty=", external.empty);
    field(" both=", external.both);
    field(" tx=", external.tx);
    field(" edges=", external.edges);
    field(" no_latch=", external.no_latch);
    field(" isolated=", LAB_SOURCES & ~external.enabled);
    field(" stopped=", external_stopped);
    field(" ext_cycles=", max_external_cycles);
#elif LAB_FRESH
    fresh_report();
#elif LAB_WORK
    work_report();
#else
    field("SCR1 source=", elbear_clock_read().source);
#endif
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
#if LAB_JITTER
    text("CYCLES");
    for (uint32_t i = 1; i < dispatches; ++i)
        field(" ", stamps[i] - stamps[i - 1]);
    text("\r\n");
#endif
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
#if LAB_MATH && !LAB_BUDGET
    for (;;)
    {
        math_run();
        math_report();
    }
#endif
#if LAB_IMU
    gy91_bus_init();
    gy91_wait_us(120000);
    uint8_t identity = 0;
    uint32_t fault = mpu_configure(gy91_exchange, gy91_wait_us, 1000U / LAB_ODR - 1U, &identity);
#if LAB_DMA
    __HAL_PCC_DMA_CLK_ENABLE();
#endif
    while (fault)
    {
        field("FAULT id=", identity);
        field(" error=", fault);
        text("\r\n");
        gy91_wait_us(500000);
    }
#endif
#if LAB_PROBE
    gy91_bus_init();
    gy91_wait_us(120000);
    for (;;)
    {
        uint8_t identity = 0;
        uint32_t start = cycles();
        uint32_t error = mpu_probe(gy91_exchange, &identity);
        uint32_t elapsed = cycles() - start;
        field("PROBE id=", identity);
        field(" error=", error);
        field(" cycles=", elapsed);
        text("\r\n");
        gy91_wait_us(500000);
        if (error)
            gy91_bus_init();
    }
#endif
#if LAB_EPIC
    external_init();
#endif
    for (;;)
    {
        run_window(BASELINE);
#if LAB_EPIC
        run_window(UART_ONCE);
        run_window(UART_HELD);
#elif LAB_FRESH
        run_window(SILENCE);
        run_window(RECOVERY);
#elif LAB_WORK
        run_window(MEDIUM);
        run_window(HEAVY);
#elif !LAB_JITTER
        run_window(BUSY_FOREGROUND);
        run_window(MASKED_TIMER);
#endif
    }
}
