# ESC / DShot300 bench tester

Standalone Elbear ACE UNO rev. 1.1.0 project based on Bearflight v4.6. The default **preview** build displays planned frames and exercises the console without configuring motor outputs. The **bench** build drives real ESCs. The user reported successful bench operation. No oscilloscope capture was recorded.

## Build

The firmware image selects the mode at startup. The default `preview` environment defines `ESC_OUTPUT=0`; `bench` defines `ESC_OUTPUT=1`. Use `#if ESC_OUTPUT`, since `#ifdef ESC_OUTPUT` would also be true in preview. Both images print their mode at boot. Press `i` if you opened the terminal after startup. Neither image links the flight state machine.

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

## Bench findings and troubleshooting

### No idle frames before the first test

The original `bench` build initialized the outputs only when a test started. An ESC powered after the board could therefore see no STOP frames while the console was idle. This was a firmware behavior; the ESC's internal state was not measured.

Commit `4882ecf` moved initialization to startup and added periodic idle STOP frames while the clock check passes. The bench console on Elbear ACE UNO rev. 1.1.0 subsequently reported:

```text
BENCH OSC32M OK | None | 1065 us | planned: 0000 0000 0000 0000
Idle STOP frames: 0000000953
```

To check for a regression, leave the selection at `None` and request `i` twice a few seconds apart. In `BENCH`, the counter should advance. The preset `1065 us` is displayed even with all four frames at zero. The count records firmware submissions, not successful reception or uninterrupted timing.

### Other possible faults and misleading results

These checks distinguish console behavior from physical output. They are not additional failures observed during the bench run.

| Symptom | Explanation and next check |
| --- | --- |
| Planned frames appear but no signal is measured | Check the `i` banner first. `PREVIEW` deliberately leaves outputs unconfigured. |
| `CLOCK FAULT` or `STOP: clock/timing fault` | Check the clock source and bus dividers. A missed timing deadline can also stop a test. Repeat in preview and check for added blocking work in the timed loop. |
| `BEEP sent` but no tone | The tester receives no acknowledgement. Check the selected channel and ESC beacon support before interpreting silence as a failed transfer. |
| Idle frame count increases but spacing looks uneven | Serial reports can interrupt the idle loop. Compare traces with and without console traffic, with the ESC disconnected. Check pulse widths separately after clock or compiler changes. |

## Verification

Both standalone builds compiled. On the board, preview mode passed selection, preparation, timed completion, cancellation and timeout checks. Example at the minimum level:

```text
PREVIEW OSC32M OK | M1 D3 | 1065 us | planned: 1643 0000 0000 0000
```

License: GPL-3.0-only · Author: dxstortedkid
