# Execution of the 500 Hz control loop on MIK32 Amur

> **Refactor Superloop · compiled images at `c2b3922`.** [Historical studies](README.md) · [Flight Core execution](../../ARCHITECTURE.md)

dxstortedkid · Architecture study · 2026-12-25 · GPL-3.0-only

## Objective

The rate controller assumes fresh observations at a fixed 2 ms interval. Changes to sensor acquisition, command processing and arithmetic can invalidate this assumption. This study locates the relevant code and state in the compiled application, distinguishes three time constraints and identifies measurements required before introducing new controller terms.

| Constraint | Engineering consequence |
| --- | --- |
| **Loop deadline:** 2,000 µs, nominally 64,000 cycles | Late work changes the spacing of samples and commands. The integrator and derivative coefficients still assume 500 Hz. |
| **Peripheral service:** approximately 86.8 µs per consecutive i-BUS byte | The loop can finish well before its deadline and still lose receiver data. A queue helps only after the hardware data register has been read. |
| **Observation age:** time since the last accepted conversion | A timely loop may repeatedly consume an old value. The next valid difference can span several physical samples. |

These three constraints require separate measurements. The [controller experiments](../../firmware/main/rate_control.md) evaluate numerical error and a specific observation gap. They do not measure instruction execution time.

## Apparatus and method

The reference was the application at `c2b3922`, Elbear ACE UNO rev. 1.1.0, MIK32 platform 0.6.0, SDK 0.3.0 and RISC-V GCC 13.2.0. Two SPIFI images were examined: `mik32v2-stored` with accelerometer profile storage and the receiver stub, and `mik32v2-ibus` with the real receiver driver and no storage. The images differ by both features.

Inspect linked section addresses, function symbols, immediate stack-pointer decrements and resolved jumps from SRAM to flash. Separately compile two integral functions under the application target flags. No firmware was uploaded. All cycle conversions below assume the nominal clock. [Board Info](../../libraries/elbear-ace-uno-bsp/examples/board-info/) previously verified the selected source and dividers through register reads.

## Clock, addressing and instruction set

[Board initialization](../../firmware/main/src/hal/board.c) enables the required clocks, requests OSC32M, checks detection within a bounded loop and selects a nominal 32 MHz internal source if detection fails. AHB, APB_M and APB_P are configured without division. The SCR1 timer divider receives 31 for nominal 1 µs ticks. The [timebase](../../firmware/main/src/hal/timebase.h) reads the low 32 bits of `mtime` and `mcycle`. At the nominal frequency these wrap every 4,294.967296 s and 134.217728 s respectively. Unsigned subtraction supports short elapsed intervals across wrap. Signed deadline comparisons require a separation below half the counter range.

The stored image gates EEPROM access on external clock detection. Startup still initializes ESC hardware even with `RC=OFF`. The receiver stub prevents arming. Keep the receiver, ESCs and propulsion supply disconnected for receiver-free tests.

| Address | Use in this build |
| --- | --- |
| `0x00050000`, `0x00060000` | Power manager and wake-up clock controls |
| `0x00081400`, `0x00081800` | USART0 console and optional USART1 receiver |
| `0x00084000` | GPIO0; set and clear registers used for four concurrent DShot channels |
| `0x00490000` | SCR1 timer control, divider and counter |
| `0x02000000`–`0x02003FFF` | 16 KiB SRAM shared by executable code, data and stack |
| `0x80000000` | External flash image, including startup and the initial copy of SRAM code |

The [private register declarations](../../firmware/main/src/hal/mik32_regs.h) describe the addresses used by the drivers. The board layer checks port and pin mappings against the BSP. The 8 KiB internal EEPROM is a separate resource; the [profile allocation](../../firmware/main/settings.md) uses only the last two 128-byte pages.

The build targets `rv32imc_zicsr_zifencei`, `ilp32`, `medlow`, `-Os`. Integer multiplication and division are present in the target ISA. The compressed extension permits two-byte instructions. No hardware floating-point extension is targeted. The compiler emits `mul` and high-product instructions for fixed-point products; some signed 64-bit divisions require `__divdi3`. Instruction count, code size and elapsed cycles are distinct quantities.

## Memory placement and call boundaries

The startup disassembly initializes `sp` at `0x02004000`, initializes data and BSS, and calls `SmallSystemInit`. That routine copies `.ram_text` from `0x800000A0` to `0x02000000`. `RAM_FUNC` requests this section and prevents inlining. A callee retains its own placement.

| Linked property | Stored | i-BUS |
| --- | ---: | ---: |
| `.ram_text` (B) | 9,604 | 9,628 |
| `_end` | `0x02002C88` | `0x02002DC8` |
| Static extent from SRAM base, including padding (B) | 11,400 | 11,720 |
| Distance from `_end` to `_heap_end` (B) | 3,944 | 3,624 |
| Linker `__stack_size` (B) | 1,024 | 1,024 |
| Static `App` object (B) | 496 | 496 |
| `rc_poll` (B) | 2 | 114 |
| `mpu_update` / `rate_pid` / `ctrl_mix_quadx` (B) | 688 / 188 / 236 | 688 / 188 / 236 |

`_heap_end` is `0x02003BF0`. Static extent includes alignment gaps; the earlier PlatformIO section total for the stored build was 11,364 B. The gap to `_heap_end` excludes the stack reservation. Neither figure measures stack high-water usage. In both images immediate stack decrements include 64 B in `flight_run`, 48 B in `flight_step`, 32 B in `ctrl_step_500hz` and 80 B in `dshot300_tx_sram`. These frames have different lifetimes. The disassembly includes tail jumps, e.g. from `ctrl_step_500hz` to the mixer. Summing all function frames would give a misleading estimate.

**Resolved flash calls.** The thirteen selected routines in the inspection tool are in SRAM in both builds. Several paths still leave SRAM:

| Caller | Flash target and conditions |
| --- | --- |
| `ctrl_reset` | `memset` clears 52 bytes; the reset path runs on every disarmed and low-throttle tick. |
| `bmp_calc_q8`, `bmp_update` | `__divdi3` during pressure compensation and relative height conversion in background work. |
| `update_inputs` | `console_accel_step` only during an active face capture. |
| `telemetry_print`, `console_handle` | Formatting, UART operations and selected commands; the stored build also calls `settings_save`. |

These are static dependencies. They establish neither a cache miss nor a timing violation. A direct jump scan cannot identify every indirect call or flash data reference. Moving all functions to SRAM would compete with state, buffers and the stack. Measure the longest relevant service gap before changing placement.

## Data flow and scheduling

The [scheduler](../../firmware/main/src/flight.c) is cooperative. `main` creates a static `App` and initializes the board, sensor, receiver, optional settings, controller, ESC and FSM. One iteration proceeds as follows:

```text
wait_for_tick: poll RC and console, service the emergency stop
  start timestamps; advance absolute deadline
  flight_step
    update_inputs: SPI1 → MPU decoding and filters → RC update → FSM
    update_control: state and setpoints → angle/rate control → Quad-X
    RC poll → ESC write → RC poll
  end critical timing
  background_step: pressure every 10 ticks, telemetry every 100, LED
  end work timing and compare with deadline
```

For starts more than one period late, `flight_run` increments `overruns` and rebases the deadline. The [work profile](../../firmware/main/src/profile.h) counts late finishes independently. Console work during `wait_for_tick` can delay a start without appearing inside the following work duration. The [previous stored-image run](../../firmware/main/imu.md#receiver-free-hardware-check-2026-12-24) observed 761 µs peak work and 221 µs peak critical time over 29,992 **disarmed** ticks. The externally loaded controller and receiver path was absent.

### SPI and observation age

[SPI1](../../firmware/main/src/gy91/bus.c) uses polling with an eight-byte FIFO limit and software chip selects. At the requested 8 MHz, 15 bytes for the MPU and seven for the BMP require nominal wire times of 15 and 7 µs respectively. This excludes chip-select transitions, polling, register access and conversion age. The transfer loop has an iteration guard proportional to length. The final `ACTIVE` wait is separately bounded; success currently depends on received length alone. A still-active peripheral at guard expiry is a case for fault injection. It has not been observed on this board.

On an unsuccessful MPU transfer, [gy91_update_imu_500hz](../../firmware/main/src/gy91.c) increments the consecutive fault count and returns before updating rates. The [MPU code](../../firmware/main/src/gy91/mpu.c) also rejects invalid bursts and a sustained frozen sequence. A successful poll can still read a repeated conversion. The application does not timestamp conversion readiness independently.

`update_inputs` uses the per-read validity flag for face capture. The normal FSM health check uses a threshold of ten consecutive errors. With an otherwise healthy armed state, nine rejected polls can therefore leave the controller running on unchanged rates for 18 ms. The interval between valid polls can reach 20 ms. The tenth consecutive failure triggers the IMU fault in the [armed FSM](../../firmware/main/src/fsm.c) before that tick's control output. The [missing-update experiment](../../firmware/main/rate_control.md#observation-gap) examines the nine-poll case. This is a source-derived possibility, not a reported bench failure.

### Receiver, console and motor timing

The [receiver driver](../../firmware/main/src/rc.c) reads at most one hardware byte per `rc_rx_pump` call. Its 64-slot ring has 63 usable entries, with a timestamp for each byte. `rc_poll` processes up to 32 entries per call. The ring cannot preserve a byte already lost at the hardware register. At 115200 baud, 8N1, consecutive bytes are separated by about 2,778 nominal cycles. The [standalone receiver experiment](../../firmware/component-tests/ibus/#uart-overruns-during-console-output) observed overruns under reporting load. Its final 50.2 µs maximum poll interval is specific to the tester.

The [ESC writer](../../firmware/main/src/esc.c) packs four channels and constructs 16 GPIO masks. It pumps RC, saves `mstatus` while clearing the machine interrupt enable bit, emits the bit sequence from SRAM, restores `mstatus` and pumps RC again. Sixteen ideal DShot300 bit periods occupy 53.33 µs. This leaves approximately 33.47 µs relative to one nominal receiver byte interval before additional work. Pulse widths and actual pump spacing have not been measured. The [console](../../firmware/main/src/uart.c) uses a separate 512-slot transmit ring and drops a character if full; missing text alone cannot establish a missed control tick.

## Cost of fractional integration

The isolated experiment compiled a dynamic-gain legacy integral and the [rational carry candidate](../../firmware/main/tools/integral.h). Both include bounds. The legacy probe writes the original integral field; the candidate writes the value and remainder.

| Probe | Object code (B) | Static instructions | Multiply and divide instructions | Compiler stack report |
| --- | ---: | ---: | --- | ---: |
| Existing arithmetic | 66 | 21 | `mul mulh mul mulh` | 0 B |
| Rational carry | 136 | 45 | `mul div rem mul` | 0 B |

Neither object required an external helper. One extra signed 32-bit remainder per axis would add 12 bytes of state before any alignment changes. The 70-byte difference applies to the isolated functions only. Inlining, register allocation, branch choice and division latency affect the integrated result. The host trial runs two calculation paths for comparison and is unsuitable for estimating board timing.

## Proposed verification sequence

1. **Host fault injection.** At the input boundary, preserve `valid`, sequence and last accepted poll time. Compare holding the last rate with freezing I and reseeding D on recovery. Exercise one through ten misses, timestamp wrap, disarm and simultaneous RC faults. Verify the existing tenth-failure transition independently of derivative policy.
2. **Receiver-free timing image.** Use a separate build without ESC initialization. Time baseline and candidate over identical input blocks via `mcycle`; report timer overhead and maxima for zero, sign reversal, saturation and release. Inspect the final ELF again. Check stack usage under the deepest tested call paths.
3. **Restored receiver.** Measure maximum cycles between hardware service attempts, UART error flags and per-stage durations with telemetry off and on. Collect counters in RAM, print after each window and quantify instrumentation overhead. Exercise pressure reads and error recovery. Use an external analyzer for DShot with propulsion disconnected.
4. **Architecture decision.** Retain cooperative scheduling until measurements identify a missed bound. If a service interval exceeds the receiver budget, first locate its stage. Evaluate bounded polling points or a dedicated RX interrupt against the measured gap and DShot masking interval. Changing the scheduler, clock or SDK would require renewed timing and peripheral validation.

## Reproduction

From `firmware/main`, with the [local toolchain](../development/environment.md):

```sh
pio run -e mik32v2-stored -e mik32v2-ibus
python tools/mik32_layout.py
tool="$HOME/.platformio/packages/toolchain-riscv/bin/riscv-none-elf"
elf=.pio/build/mik32v2-stored/firmware.elf
"$tool-readelf" -A -SW "$elf"
"$tool-objdump" -d --disassemble=SmallSystemInit "$elf"
"$tool-objdump" -d --disassemble=ctrl_reset "$elf"
"$tool-objdump" -d --disassemble=rate_pid "$elf"
```

The [inspection tool](../../firmware/main/tools/mik32_layout.py) accepts explicit ELF paths and a `--prefix` ending in `riscv-none-elf-`. It checks the current symbol names and memory bounds. Reassess the checks after changing linker scripts, compiler flags or function boundaries.
