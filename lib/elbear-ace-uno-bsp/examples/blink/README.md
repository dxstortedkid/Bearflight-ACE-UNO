# Blink

Standalone LED check for the Elbear ACE UNO rev. 1.1.0 (8 MB). The local board manifest and `include/elbear_pins.h` map the hardware. The vendor HAL controls the LED.

## Build

Install PlatformIO Core and the vendor's MIK32 platform 0.6.0 with `framework-mik32v2-sdk` 0.3.0. Open this directory as a PlatformIO project or run:

```sh
pio run
```

The SPIFI image is `.pio/build/elbear/firmware.hex`. Building does not write to the board.

## Upload over USB

With the Elbear USB bootloader and a separately installed `elbear_uploader`, run the following from the example directory. Replace `/dev/ttyUSB0` with the port shown by `pio device list`.

```sh
elbear_uploader .pio/build/elbear/firmware.hex --com=/dev/ttyUSB0
```

`Uploaded successfully.` confirms the transfer. Check the LED separately.

## Board check

After loading the image, observe the user LED on P2.7. Expect alternating on and off states about every 500 ms. Press reset and check that blinking resumes. This visual check does not measure clock accuracy.

**Verified on hardware:** The user LED blinked after USB upload on an Elbear ACE UNO rev. 1.1.0 (8 MB) with the example from commit `cf44776`.

License: GPL-3.0-only · Author: dxstortedkid
