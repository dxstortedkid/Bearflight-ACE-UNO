/* SPDX-License-Identifier: GPL-3.0-only */
#include "settings.h"
#include "mik32_hal_eeprom.h"
#include "mik32_hal_pcc.h"

/* Elron reserves 0x1C00..0x1FFF for applications. Restrict all operations to
 * the last two pages. Addresses are byte offsets, lengths are 32-bit words. */
enum
{
    FIRST = 0x1F00,
    PAGE_BYTES = 128,
    WORDS = 32,
    TIMEOUT = 100000
};

static HAL_EEPROM_HandleTypeDef device = {.Instance = EEPROM_REGS,
                                          .Mode = HAL_EEPROM_MODE_TWO_STAGE,
                                          .ErrorCorrection = HAL_EEPROM_ECC_ENABLE,
                                          .EnableInterrupt = HAL_EEPROM_SERR_DISABLE};

static bool prepare(void)
{
    __HAL_PCC_EEPROM_CLK_ENABLE();
    return HAL_EEPROM_WaitBusy(&device, TIMEOUT) == HAL_OK && HAL_EEPROM_Init(&device) == HAL_OK;
}

bool settings_read_page(unsigned slot, SettingsPage *page)
{
    if (slot > 1 || !prepare())
        return false;
    uint16_t address = FIRST + slot * PAGE_BYTES;
    if (HAL_EEPROM_Read(&device, address, page->word, WORDS, TIMEOUT) != HAL_OK)
        return false;
    /* Check the APB register read against the independent AHB address path. */
    const volatile uint32_t *mapped = (const volatile uint32_t *)(EEPROM_BASE_ADDRESS + address);
    for (unsigned i = 0; i < WORDS; ++i)
        if (mapped[i] != page->word[i])
            return false;
    return true;
}

bool settings_write_page(unsigned slot, SettingsPage *page)
{
    if (slot > 1 || !prepare())
        return false;
    uint16_t address = FIRST + slot * PAGE_BYTES;
    HAL_EEPROM_CalculateTimings(&device, 32000000);
    EEPROM_REGS->NCYCEP1 = device.Timings.N_EP_1;
    EEPROM_REGS->NCYCEP2 = device.Timings.N_EP_2;
    if (HAL_EEPROM_Erase(&device, address, WORDS, HAL_EEPROM_WRITE_SINGLE, TIMEOUT) != HAL_OK)
        return false;
    return prepare() && HAL_EEPROM_Write(&device, address, page->word, WORDS,
                                         HAL_EEPROM_WRITE_SINGLE, TIMEOUT) == HAL_OK;
}
