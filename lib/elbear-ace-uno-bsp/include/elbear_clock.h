/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file elbear_clock.h
 * @brief Read-only MIK32 clock diagnostics (K1948VK018, table 168).
 * @author dxstortedkid
 */
#ifndef ELBEAR_ACE_UNO_CLOCK_H
#define ELBEAR_ACE_UNO_CLOCK_H

#include <stdbool.h>
#include <stdint.h>
#include "mik32_hal_pcc.h"

typedef enum
{
    ELBEAR_CLOCK_OSC32M = PM_AHB_CLK_MUX_OSC32M_M,
    ELBEAR_CLOCK_HSI32M = PM_AHB_CLK_MUX_HSI32M_M,
    ELBEAR_CLOCK_OSC32K = PM_AHB_CLK_MUX_OSC32K_M,
    ELBEAR_CLOCK_LSI32K = PM_AHB_CLK_MUX_LSI32K_M
} elbear_clock_source_t;

typedef struct
{
    elbear_clock_source_t source; /**< Source selected by the system multiplexer. */
    uint32_t nominal_hz;          /**< SDK nominal frequency before division, not a measurement. */
    uint16_t ahb_div, apb_m_div, apb_p_div; /**< Actual divisors, 1..1024. */
    bool osc32m, hsi32m, osc32k, lsi32k;    /**< Frequency monitor detection flags. */
    bool automatic_fallback;
} elbear_clock_info_t;

/** Read the clock registers once each. The snapshot is not atomic during clock switching. */
static inline elbear_clock_info_t elbear_clock_read(void)
{
    const uint32_t mux = PM->AHB_CLK_MUX;
    const uint32_t status = PM->FREQ_STATUS;
    elbear_clock_info_t info = {
        .source = (elbear_clock_source_t)(mux & PM_AHB_CLK_MUX_M),
        .ahb_div = (PM->DIV_AHB & PM_DIV_AHB_MAX_VALUE) + 1U,
        .apb_m_div = (PM->DIV_APB_M & PM_DIV_APB_M_MAX_VALUE) + 1U,
        .apb_p_div = (PM->DIV_APB_P & PM_DIV_APB_P_MAX_VALUE) + 1U,
        .osc32m = (status & PM_FREQ_STATUS_OSC32M_M) != 0,
        .hsi32m = (status & PM_FREQ_STATUS_HSI32M_M) != 0,
        .osc32k = (status & PM_FREQ_STATUS_OSC32K_M) != 0,
        .lsi32k = (status & PM_FREQ_STATUS_LSI32K_M) != 0,
        .automatic_fallback = (mux & PM_AHB_FORCE_MUX_M) == 0,
    };
    switch (info.source)
    {
    case ELBEAR_CLOCK_OSC32M:
        info.nominal_hz = OSC_SYSTEM_VALUE;
        break;
    case ELBEAR_CLOCK_HSI32M:
        info.nominal_hz = HSI_VALUE;
        break;
    case ELBEAR_CLOCK_OSC32K:
        info.nominal_hz = OSC_CLOCK_VALUE;
        break;
    case ELBEAR_CLOCK_LSI32K:
        info.nominal_hz = LSI_VALUE;
        break;
    }
    return info;
}

#endif /* ELBEAR_ACE_UNO_CLOCK_H */
