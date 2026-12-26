/* SPDX-License-Identifier: GPL-3.0-only */
/** @author dxstortedkid */
#include "store.h"
#if CORE_CONFIG
#include "elbear.h"
#include "mik32_hal_eeprom.h"
#include "mik32_hal_pcc.h"
#include "targets/elbear.h"

enum
{
    WORDS = sizeof(ConfigPage) / sizeof(uint32_t),
    TIMEOUT = 100000
};
_Static_assert(TARGET_EEPROM % sizeof(ConfigPage) == 0 && TARGET_EEPROM >= 0x1c00 &&
                   TARGET_EEPROM + 2 * sizeof(ConfigPage) <= 0x1f00,
               "Keep bootloader and legacy calibration pages intact");

static HAL_EEPROM_HandleTypeDef device = {.Instance = EEPROM_REGS,
                                          .Mode = HAL_EEPROM_MODE_TWO_STAGE,
                                          .ErrorCorrection = HAL_EEPROM_ECC_ENABLE,
                                          .EnableInterrupt = HAL_EEPROM_SERR_DISABLE};

static bool prepare(unsigned slot)
{
    if (slot >= 2)
        return false;
    __HAL_PCC_EEPROM_CLK_ENABLE();
    return HAL_EEPROM_WaitBusy(&device, TIMEOUT) == HAL_OK && HAL_EEPROM_Init(&device) == HAL_OK;
}

static bool read_page(unsigned slot, ConfigPage *page)
{
    if (!prepare(slot))
        return false;
    uint16_t offset = TARGET_EEPROM + slot * sizeof(*page);
    if (HAL_EEPROM_Read(&device, offset, page->word, WORDS, TIMEOUT) != HAL_OK ||
        HAL_EEPROM_WaitBusy(&device, TIMEOUT) != HAL_OK)
        return false;
    /* SDK 0.3.0 performs the two distinct AHB reads required by erratum 2.1. */
    const volatile uint32_t *mapped = (const volatile uint32_t *)(EEPROM_BASE_ADDRESS + offset);
    for (unsigned i = 0; i < WORDS; ++i)
        if (mapped[i] != page->word[i])
            return false;
    return true;
}

static bool write_page(unsigned slot, ConfigPage *page)
{
    if (!prepare(slot))
        return false;
    uint16_t offset = TARGET_EEPROM + slot * sizeof(*page);
    HAL_EEPROM_CalculateTimings(&device, ELBEAR_BOARD_CPU_HZ);
    EEPROM_REGS->NCYCEP1 = device.Timings.N_EP_1;
    EEPROM_REGS->NCYCEP2 = device.Timings.N_EP_2;
    if (HAL_EEPROM_Erase(&device, offset, WORDS, HAL_EEPROM_WRITE_SINGLE, TIMEOUT) != HAL_OK)
        return false;
    return prepare(slot) && HAL_EEPROM_Write(&device, offset, page->word, WORDS,
                                             HAL_EEPROM_WRITE_SINGLE, TIMEOUT) == HAL_OK;
}

const ConfigPort eeprom_port = {read_page, write_page};
#endif
