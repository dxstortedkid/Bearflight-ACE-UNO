# UART Echo

Standalone USART0 loopback check for Elbear ACE UNO rev. 1.1.0 (8 MB).
The board echoes each byte unchanged at 115200 baud, 8N1. It stays silent until it receives data.

## Build and upload

Install PlatformIO Core, MIK32 platform 0.6.0, `framework-mik32v2-sdk` 0.3.0 and the Elbear uploader. Run from this directory, replacing `/dev/ttyUSB0` with your USB serial port.

```sh
pio run
elbear_uploader .pio/build/elbear/firmware.hex --com=/dev/ttyUSB0
```

## Verify

Close other serial monitors. Use Python 3 with `pyserial` installed:

```sh
python3 check_echo.py /dev/ttyUSB0
```

The script waits three seconds after opening the port, then compares text, all byte values and a longer binary block. Observed on the 8 MB board:

```text
PASS: 22 bytes
PASS: 256 bytes
PASS: 4096 bytes
```

For manual testing, disable local echo in your terminal and wait three seconds before typing. Each character should appear once.

License: GPL-3.0-only · Author: dxstortedkid
