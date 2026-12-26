/* SPDX-License-Identifier: GPL-3.0-only */
/**
 * @file elbear_board.h
 * @brief Hardware profile for the 8 MiB Elbear ACE UNO.
 * @author dxstortedkid
 */
#ifndef ELBEAR_ACE_UNO_BOARD_PROFILE_H
#define ELBEAR_ACE_UNO_BOARD_PROFILE_H

#define ELBEAR_BOARD_NAME     "Elbear ACE UNO"
#define ELBEAR_BOARD_REVISION "1.1.0"
#define ELBEAR_BOARD_MCU      "MIK32 Amur (K1948VK018)"

/** Nominal CPU frequency, not a runtime clock measurement. */
#define ELBEAR_BOARD_CPU_HZ 32000000UL
#define ELBEAR_BOARD_IO_MV  3300U

/** Physical capacities in bytes, before application and runtime reservations. */
/** @{ */
#define ELBEAR_BOARD_EEPROM_BYTES (8UL * 1024UL)
#define ELBEAR_BOARD_SRAM_BYTES   (16UL * 1024UL)
#define ELBEAR_BOARD_FLASH_BYTES  (8UL * 1024UL * 1024UL)
/** @} */

#endif /* ELBEAR_ACE_UNO_BOARD_PROFILE_H */
