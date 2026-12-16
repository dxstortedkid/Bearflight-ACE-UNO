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

Both ports use 115200 8N1. Reports start automatically at four per second. Press `s` to pause or resume printing, `i` for one report, `r` to clear statistics or `?` for help. Reception continues while printing is paused.

```text
WAIT fps=0 bytes=0 valid=0 checksum=0 gaps=0 uart=0
```

- `WAIT`: no valid frame since startup or reset. If `bytes` stays zero, check receiver power, output mode and D7 wiring.
- `DATA`: a valid frame arrived within 350 ms. `CH1` through `CH14` show one snapshot, not a radio link quality measurement. A receiver can keep sending frames after losing its transmitter.
- `STALE`: no fresh frame for at least 350 ms. Old values are hidden.

`fps` counts valid frames in the last completed second. `bytes` counts bytes accepted by the UART, `valid` counts checksum-valid frames, `checksum` counts rejected checksums, `gaps` counts discarded partial frames and `uart` counts UART error events.

## Verification

The board console and `WAIT` state were verified on hardware. Live receiver data has not yet been verified. To check the parser independently on Linux:

```sh
cc -std=c11 -Iinclude tests/parser.c src/ibus.c -o /tmp/ibus-parser
/tmp/ibus-parser
```

The test covers channel decoding, checksum rejection, truncated frames and timestamp wraparound.

License: GPL-3.0-only · Author: dxstortedkid
