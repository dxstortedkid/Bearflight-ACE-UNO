# FlySky i-BUS monitor

Standalone receive-only monitor for Elbear ACE UNO rev. 1.1.0. It displays the 14 raw words in each 32-byte i-BUS servo frame. The receiver may populate fewer channels. The monitor does not assign controls or drive motor outputs.

## Setup

Connect the receiver's i-BUS servo output to D7 (P1.8, USART1 RX) and share ground. Use a 3.3 V compatible signal. The sensor telemetry port and S.BUS use different protocols.

With PlatformIO, MIK32 platform 0.6.0 and SDK 0.3.0 installed, run from this directory. The USB bootloader requires the separate Elbear uploader. Replace the port as needed.

```sh
pio run
elbear_uploader .pio/build/elbear/firmware.hex --com=/dev/ttyUSB0
pio device monitor --port /dev/ttyUSB0 --baud 115200
```

## Console

Both ports use 115200 8N1. Reports start automatically at four per second.

| Key | Action |
| --- | --- |
| `s` | Pause or resume printing. Reception and statistics continue. |
| `i` | Print one snapshot. |
| `m` | Print a snapshot and channel statistics since startup or reset. |
| `r` | Clear statistics and wait for a new frame. |
| `?` | Show help. |

```text
WAIT fps=0 bytes=0 valid=0 checksum=0 gaps=0 uart=0 ORE=0 NF=0 FE=0 PE=0 max_ticks=0 err_ticks=0
```

- `WAIT`: no valid frame since startup or reset. If `bytes` stays zero, check receiver power, output mode and D7 wiring.
- `DATA`: a valid frame arrived within 350 ms. `CH1` through `CH14` show one snapshot, not a radio link quality measurement. A receiver can keep sending frames after losing its transmitter.
- `STALE`: no fresh frame for at least 350 ms. Old values are hidden.

`fps` counts valid frames in the last completed second. `bytes` counts bytes accepted by the UART, `valid` counts checksum-valid frames, `checksum` counts rejected checksums, `gaps` counts discarded partial frames and `uart` counts UART error events.

## FS-i6 and FS-A8S setup

The monitor records each channel's minimum and maximum on every valid frame, even between reports. For CH1–4, `center` is the signed deviation from 1500, with 500 units per 100%. This is a raw scale, including for throttle. CH5 and CH6 are treated as two-position switches: `HIGH` starts at 1500. `changes` counts threshold crossings, skipping the first sample after a stale interval.

The [FS-A8S manual](https://www.flyskytech.com/u_file/photo/20210426/FS-A8S%E8%AF%B4%E6%98%8E%E9%A1%B520210426.pdf) maps CH14 linearly from 1000–2000 to 0–100% RSSI. This interpretation is receiver-specific. Other receivers may use CH14 for a normal channel.

## UART diagnostics

`ORE` indicates overrun, `NF` noise, `FE` framing and `PE` parity. Multiple flags can occur in one `uart` event. `gaps` includes partial frames discarded after an error or an inter-byte gap over 3 ms.

`max_ticks` is the longest interval between starts of receiver polls. `err_ticks` is the interval preceding the latest observed UART error, not the exact time the byte waited. At 32 MHz one 115200 8N1 byte takes about 2778 cycles (86.8 µs). The polling loop, parser and console formatting run from SRAM to reduce delays during printing.

## Verification

Tested on Elbear ACE UNO rev. 1.1.0 with an FS-i6 and FS-A8S. To reproduce, press `r`, move the sticks and switches, then press `m`. Expect about 143 valid frames per second, changing ranges on CH1–6 and stable error counters. To compare with printing paused, press `s`, reset with `r`, then request `i` after the same interval.

To check the parser independently on Linux:

```sh
cc -std=c11 -Iinclude tests/parser.c src/ibus.c -o /tmp/ibus-parser
/tmp/ibus-parser
```

The test covers channel decoding, ranges, switch transitions, checksum rejection, truncated frames and timestamp wraparound.

License: GPL-3.0-only · Author: dxstortedkid
