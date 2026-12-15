# ESC / DShot300 bench tester

Standalone Elbear ACE UNO rev. 1.1.0 project based on Bearflight v4.6. The default **preview** build displays planned frames and exercises the console without configuring motor outputs. The **bench** build drives real ESCs. It has not been validated with an ESC or oscilloscope.

## Build

Install MIK32 PlatformIO platform 0.6.0 and `framework-mik32v2-sdk` 0.3.0. Open this directory as a PlatformIO project.

```sh
pio run -e preview
pio run -e bench
```

Each image is in `.pio/build/<environment>/firmware.hex`. For the USB bootloader, use the separate Elbear uploader:

```sh
elbear_uploader .pio/build/preview/firmware.hex --com=/dev/ttyUSB0
pio device monitor --port /dev/ttyUSB0 --baud 115200
```

## Console

Wait three seconds after opening the port. Press `i` to verify the build mode and clock. Commands are single keystrokes.

On startup `bench` sends STOP on all four channels while the clock check passes. `i` reports the number of idle STOP frames submitted by the firmware, not acknowledgements from the ESC. The displayed level is a preset; with `None` selected all four frames are zero. Blocking serial reports can briefly interrupt the idle stream.

| Key | Action |
| --- | --- |
| `?`, `i` | Help or selection and planned 16-bit frames (hex) |
| `1`–`4` | Select one channel and reset its level to 1065 |
| `b` | Request beacon tone 3 on the selected ESC only. Preview simulates the request. |
| `+`, `-` | Change the planned level by 5, bounded to 1065–1100 |
| `a` | Begin two seconds of STOP frames, then wait for `READY` |
| `g` | During the five-second READY window, request one pulse of up to one second |
| Space, `x` | Cancel or stop. Any non-newline key during the pulse stops it. |

Example: press `1`, then `b` to identify M1. Wait for the tone to finish. Press `a`, wait for `READY`, then press `g` once. The channel returns to STOP after one second and must be selected again. `BEEP sent` confirms transmission, not an ESC response.

The level is the v4.6 microsecond-equivalent input, not a PWM signal, RPM or measured thrust. The console clears the selection after each test. A disconnected terminal cannot send a stop key; the timed pulse still ends locally. No commands change direction or write ESC settings.

## Output mapping

| Motor | Position in v4.6 | Header | GPIO |
| --- | --- | --- | --- |
| M1 | Rear right | D3 | P0.0 |
| M2 | Front right | D5 | P0.1 |
| M3 | Rear left | D6 | P0.2 |
| M4 | Front left | D9 | P0.3 via SEL_NSS0 low |

**Remove all propellers and secure the motors before powering an ESC.** Check the `bench` waveform with the ESC disconnected first. The ESC and board need a common signal ground. A valid clock or planned frame does not confirm reception.

The transmitter reuses the v4.6 SRAM delay loops for nominal 32 MHz OSC32M and 500 Hz frame refresh. It requires undivided AHB and APB_P. Verify pulse widths after toolchain or clock changes. The test only sends unidirectional DShot300; it has no RC, IMU, mixer, RPM feedback or PWM dependency.

## Verification

Both standalone builds compiled. On the board, preview mode passed selection, preparation, timed completion, cancellation and timeout checks. Example at the minimum level:

```text
PREVIEW OSC32M OK | M1 D3 | 1065 us | planned: 1643 0000 0000 0000
```

License: GPL-3.0-only · Author: dxstortedkid
