# Persistent accelerometer profile

> **Refactor Superloop · historical copy.** [Study index](../../docs/historical/README.md) · [Maintained source](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/refactor-superloop/firmware/main) · [Current Flight Core](../../ARCHITECTURE.md)

`pio run -e mik32v2-stored` builds an opt-in, receiver-free application for the original MPU-6500 mounting. The default, calibrated, i-BUS and recorder images ignore EEPROM settings. Keep the receiver, ESCs and propulsion battery disconnected. The application initializes the motor outputs even with `RC=OFF`.

## Use

1. Verify the memory map below before using this image. Upload the SPIFI image by USB. At 115200 baud check `[EEPROM]`, the MPU ID `0x70`, `OSC32M`, `RC=OFF` and `DISARMED`. `v` reports the active RAM profile.
2. With a new module, allow temperature to settle and perform [six-position calibration](README.md#six-position-accelerometer-calibration). Apply with `y`, wait for `DISARMED`, check `v`. Gyro calibration still runs on every startup.
3. Press `w`, then `!` to save the active accelerometer profile. To restore zero offsets and unit gains instead, use `d` then `!`. Send individual characters without line endings. Another character cancels the pending confirmation. Complete or discard pending face captures before saving.
4. Wait for `[EEPROM] Verified; reset now`. A confirmed write attempt stops the receiver-free loop until reset, including on failure. EEPROM operations can exceed a 2 ms deadline. Never remove power during programming. Reset, confirm `[EEPROM] Profile loaded` and compare `v` with the saved values.

The profile belongs to the physical sensor and its mounting. An identical chip ID cannot distinguish a replacement. Restore identity and recalibrate when replacing the module. The save command does not preserve gyro bias, pressure, PID gains or other flight settings.

## Memory and failure handling

Elbear ACE UNO rev. 1.1.0 uses an [EEPROM bootloader](https://gitflic.ru/project/elron-tech/elbear_fw_bootloader). The [Elron Arduino BSP](https://gitflic.ru/project/elron-tech/elbear_arduino_bsp) at `8e38c267` defines eight user pages starting at byte offset `0x1C00` in `libraries/EEPROM/src/EEPROM.h`. Reserve the final two 128-byte pages exclusively for Bearflight: `0x1F00` and `0x1F80`. Do not use this backend with different bootloader layouts, EEPROM-linked firmware or overlapping application data.

The [backend](src/settings/eeprom.c) bounds the slot, uses single-page HAL operations and cross-checks the APB read against memory-mapped AHB data. The [store](src/settings/store.c) uses 32 little-endian words per page: `BFA1` magic/version, generation, three signed Q16.16 offsets, three signed Q16.16 gains, zero padding and a final word containing CRC-16/CCITT-FALSE of the first 124 bytes. Calibration limits match `accel_fit`. The newest of two consecutive generations wins, including across wrap. A changed profile goes to the opposite page, followed by full readback. Saving identical values skips programming.

- **Empty:** uniform zero or erased `0xFF` pages. Standard `mik32v2-stored` starts with identity. A save is always explicit.
- **Possible:** unknown data, inconsistent generations, invalid CRC or out-of-range coefficients. Writes are blocked. A single valid page can still load even if the other is damaged. Otherwise startup retains the build default. Check the version and page allocation; do not erase the bootloader to clear an application fault.
- **Possible:** read, write or verification failure. Reset and inspect the startup status and `v`. Investigate supply, memory map and clock. A read failure disables saving for that session.

## Verification

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude tests/settings.c src/settings/store.c -o /tmp/bearflight-settings
/tmp/bearflight-settings
```

The host test models every truncated page write from 0 to 31 words, all 1,024 single-bit flips in the newest page, unknown contents, invalid profiles, read failure, generation wrap and redundant saves. Power was never deliberately interrupted during physical programming.

**Bench, 2026-12-23:** both pages initially read empty. A temporary `mik32v2-stored` build with `GY91_BENCH_PROFILE=1` seeded the previously measured individual profile. A single confirmed save verified successfully. A fresh normal `mik32v2-stored` build without those compiled coefficients returned offsets `{361, 5, 4008}` and gains `{65382, 65292, 65007}` after reflashing and restarting. The first attempt to disconnect USB was incomplete. This exercised the first page. Alternation and restoring identity were tested on the host. A full interactive six-face save on the board remains pending.

The installed build uses 11,284 B RAM and 20,320 B flash. After restart, 7,594 disarmed ticks with telemetry had 191/220/732 µs minimum/mean/maximum work, 1998–2002 µs periods, 221 µs critical peak, zero late finishes, overruns or SPI errors.

**USB reconnect, 2026-12-24:** the Linux kernel logged a USB disconnect at 00:02:43 and reattachment at 00:02:46 local time. Opening the serial port reset the USB-powered board. `[EEPROM] Profile loaded` appeared and both `v` checks returned the same six coefficients as above, without reflashing or saving again. All 76 reports showed `DISARMED`, `RC=OFF`, `PRE=0x22` and four STOP commands. The 7,594 ticks had 192/220/727 µs work, 1998–2002 µs periods, 221 µs critical peak and zero late finishes, overruns or SPI errors. Armed timing remains unverified.

License: GPL-3.0-only · Author: dxstortedkid
