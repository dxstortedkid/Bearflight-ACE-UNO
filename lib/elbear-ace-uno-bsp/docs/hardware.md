# Elbear ACE UNO hardware profile

The BSP targets **revision 1.1.0 with 8 MiB of external flash**. The manufacturer also lists 16 MB and 32 MB variants. The board revision alone does not identify the installed capacity.

## Board identity

| Property | Value | Constant in [elbear_board.h](../include/elbear_board.h) |
| --- | --- | --- |
| Board | Elbear ACE UNO | `ELBEAR_BOARD_NAME` |
| PCB revision | 1.1.0 | `ELBEAR_BOARD_REVISION` |
| MCU | MIK32 Amur (К1948ВК018), 32-bit RISC-V | `ELBEAR_BOARD_MCU` |
| Nominal CPU clock | 32 MHz | `ELBEAR_BOARD_CPU_HZ` |
| I/O logic level | 3.3 V | `ELBEAR_BOARD_IO_MV` |

The USB Type-C supply is 5 V. The board's I/O logic level is **3.3 V**. See the [pinout](pinout.md) for shared signals.

## Memory

| Region | Physical capacity | BSP constant |
| --- | ---: | --- |
| Internal EEPROM | 8,192 bytes | `ELBEAR_BOARD_EEPROM_BYTES` |
| Internal SRAM | 16,384 bytes | `ELBEAR_BOARD_SRAM_BYTES` |
| External flash | 8,388,608 bytes | `ELBEAR_BOARD_FLASH_BYTES` |

The MCU's 2 GiB external address window is not the capacity of the flash chip. For an EEPROM build, compare the image size against 8 KiB even if a generic build report displays the external flash capacity.

## Sources

- [Elron](https://elron.tech/), *Elbear ACE UNO*, revision 11.08.24, pp. 1–2: board specifications and header assignments. File: `opisanie-elbear-ace_uno-rev.1.1-11.08.1-a3.pdf`.
- *Техническое описание К1948ВК018, К1948ВК015. RISC-V микроконтроллер MIK32 АМУР*, v2.2.3, p. 13: memory map. File: `mik32_datasheet_v2_2_3-1.pdf`.
- [MIK32V2 SDK](https://gitflic.ru/project/mikron-mik32/framework-mik32v2-sdk) 0.3.0: `shared/ldscripts/eeprom.ld` and `shared/ldscripts/spifi.ld`.
