# Board Info

Prints the Elbear ACE UNO hardware profile and selected system clock over USART0 about every two seconds. The local `boards/` and `include/` directories contain the board manifest and profile headers so the project builds independently.

## Run

With PlatformIO Core, MIK32 platform 0.6.0 and `framework-mik32v2-sdk` 0.3.0 installed, run these commands from this directory. The upload step uses the separately installed Elbear uploader and USB bootloader. Replace `/dev/ttyUSB0` with your port from `pio device list`.

```sh
pio run
elbear_uploader .pio/build/elbear/firmware.hex --com=/dev/ttyUSB0
pio device monitor --port /dev/ttyUSB0 --baud 115200
```

## Observed output

Two consecutive reports matched on the Elbear ACE UNO rev. 1.1.0 at 115200 baud (8N1):

```text
[Board Info] Elbear ACE UNO rev 1.1.0
MCU: MIK32 Amur (K1948VK018)
BSP: 0.1.0
SRAM: 16 KiB
EEPROM: 8 KiB
Flash: 8 MiB
Clock source: OSC32M (nominal 32000000 Hz)
OSC32M: detected
HSI32M: detected
OSC32K: detected
LSI32K: detected
Auto fallback: enabled
Dividers: AHB=1 APB_M=1 APB_P=1
```

The board identity, memory sizes and BSP version come from the compiled headers. Each report calls `elbear_clock_read()` without changing the clock configuration. The selected source and detected signals are separate: OSC32M and HSI32M can both be present. The displayed frequency is nominal, not a measurement of oscillator accuracy.

License: GPL-3.0-only · Author: dxstortedkid
