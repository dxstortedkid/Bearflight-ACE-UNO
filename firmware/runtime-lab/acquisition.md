# Bounded SPI acquisition and MPU6500 readiness

> **Runtime Lab · isolated experiment.** [Experiment index](../../docs/experiments/README.md) · [Integrated Flight Core results](../../docs/verification/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-25 · [Stages 06–07](../../docs/experiments/irq-roadmap.md)

## Objective

Measure the time required for a 16-byte full-duplex transaction under
SCR1 scheduling. Determine how often a completed read reports new sensor
data when the MCU and sensor have independent clocks. Repeat at two
foreground loads. No estimator, controller or actuator runs in this test.

## Implementation evidence

Use the [MIK32 description, errata and board drawing](../../docs/architecture/irq-study.md#hardware-evidence)
in that order for chip behavior, exceptions and physical routing.

| Layer | Evidence and implementation |
| --- | --- |
| [MIK32 SPI](../shared/mik32_spi.h) | M pp. 161–164, 169–179, tables 83–89. APB accesses are 32-bit. Both FIFOs hold eight bytes. Account for one RX byte per TX byte, including the command byte. Limit outstanding writes to eight and test `TX_FIFO_FULL`. `TX_FIFO_NOT_FULL` depends on the threshold. |
| [Elbear and harness](../shared/elbear_gy91.h) | M pin functions, E §7.2, B p. 2. SPI1 uses P1.0/1/2 for MISO/MOSI/SCLK (D12/D11/D13). P1.3 must use the serial function with pull-up even with GPIO selects. Leave D10 open; do not drive P1.6 to change its switch. Preload D4/P0.8 and D8/P1.9 high before enabling outputs. Only D4 selects the MPU. |
| [MPU6500](../shared/mpu6500.h) | InvenSense [PS-MPU-6500A-01 rev. 1.3](https://github.com/libdriver/mpu6500/blob/9d1b7f425b05edd9621f710e40cb84d381216577/datasheet/mpu6500_product_specification.pdf), table 7 and §§6.1, 6.5; [RM-MPU-6500A-00 rev. 2.1](https://github.com/libdriver/mpu6500/blob/9d1b7f425b05edd9621f710e40cb84d381216577/datasheet/mpu6500_register_map.pdf), §§4.4–4.8, 4.19–4.21, 4.33–4.35. Manufacturer documents obtained from a mirror. The protocol accepts transfer and delay functions, with no board pin names or controller registers. |

The local Mikron PDF matched the SHA-256 in the source index. The errata
download required disabling certificate verification; the master-mode
requirement also appears in M and SDK 0.3.0. M p. 162 describes writing
one to clear overflow, while table 85 specifies read-clear behavior. The
driver checks faults on **each** status read during a transfer. It never
depends on the flag remaining set. Setup uses the documented status write
and clears residual status before enabling the bus.

Use mode 0, software CS and a divider of 32 for nominal 1 MHz. The product
specification lists a higher read rate for selected registers, but §6.5
gives 1 MHz for general SPI operations. Use one conservative rate for both
configuration and data. Wait 120 ms before the first access. Hold CS for
at least one nominal microsecond before and after the exchange. Require
the requested RX count and `SPI_ACTIVE=0` before deselecting. The 400 µs
cycle-counter budget covers the exchange loop. It excludes CS timing and
cleanup. The 128 µs wire time at 1 MHz excludes interword gaps.

## Procedure

Use the [same serial-reset bench](bench.md#setup) and the [D4/D8 harness](../component-tests/gy91/).
Check pin ownership, 3.3 V logic and a common ground before connecting.
No receiver, ESCs or propulsion supply. The diagnostic owns SPI1 and both
chip selects. It does not initialize USART1 or write EEPROM.

1. Flash `mpu-probe` first. It sends `F5 00` every 500 ms plus reporting
   time. Require repeated `PROBE id=112 error=0` responses. Ten reads
   returned `0x70` on the board; the first cost 1,445 cycles and the
   remaining nine cost 715 cycles each. A port reopen can reset the MCU.
2. The acquisition images check identity before making any sensor write.
   They request SPI-only operation, enable all axes, disable external
   interrupts and FIFO inputs, select ±250 °/s and ±2 g, and set both
   DLPF fields to 2. Check programmed fields by readback, except the
   self-clearing interface reset. Verify identity again. Only volatile
   sensor configuration is changed. It can survive an MCU-only reset.
3. Use a single transfer starting at `INT_STATUS` (`0x3A`), then read
   acceleration, temperature and angular rate through `0x48` with CS low.
   Retain the axes only for status `0x01`. Status zero leaves the previous
   values unchanged. With all other interrupt sources disabled, latch a
   fault for any other status. A stuck-high MISO line would otherwise set
   the ready bit. A stuck-low line may look like silence.
4. Each profile records five groups of three two-second windows. Perform
   0, 256 or 512 [integer iterations](load.md) after every poll, including
   polls without new data. This holds computational demand independent
   of the ready count. A flight controller would require a validated new
   observation before updating its state.

`sample_cycles` includes the SPI call, CS timing and sample decoding;
`work_cycles` also includes accounting and synthetic computation.
`finish_us` includes dispatch delay. These are window maxima. `gap_cycles`
is the longest interval between **completed** ready reads inside a window.
It excludes gaps across reports and is not the physical conversion time.
The six axis fields are the final accepted codes as unsigned 16-bit
patterns. Subtract 65536 for values above 32767. No calibration is applied.

## Board results

The first series preceded the unexpected-status check. At 1 kHz polling
and 1 kHz sensor output, 29,923 of 30,000 polls reported readiness. The
worst finish with 512 iterations was 842 µs. After adding status validation
the three profiles were rebuilt and repeated. The following tables use
only the final series (`91d0f12`). Compiler layout and execution paths can
change between builds. The difference in peak time cannot be attributed
to one additional condition.

| Environment | Poll / sensor rate (Hz) | Reads | Ready | Ready per window, min / median / max | Longest ready gap (cycles) |
| --- | ---: | ---: | ---: | --- | ---: |
| `imu-500` | 500 / 500 | 15000 | 14979 | 997 / 1000 / 1000 | 128010 |
| `oversample-1000` | 1000 / 500 | 30000 | 15000 | 1000 / 1000 / 1000 | 96008 |
| `imu-1000` | 1000 / 1000 | 30000 | 29921 | 1994 / 1995 / 1995 | 64013 |

Across 45 windows, every timer release was dispatched. All 75,000
transactions completed with zero reported transport or status faults,
timeouts and late finishes. The maxima of timer IRQ lateness, foreground
dispatch delay and instrumented ISR duration were 1 µs, 9 µs and 182 cycles
respectively. The sample path peaked at 5,905 cycles (184.53 µs at nominal
32 MHz). The acquisition images used 1,336 bytes of static SRAM including
alignment. The linked ISR remained a leaf with a 48-byte stack frame.

| Iterations after each read | Peak work (cycles) | Peak finish (µs) | Time to next 1 kHz deadline at finish read (µs) |
| ---: | ---: | ---: | ---: |
| 0 | 6323 | 212 | 788 |
| 256 | 17168 | 551 | 449 |
| 512 | 27920 | 887 | 113 |

The reported sample, work and finish maxima were constant across windows
for a given load, so their medians and nearest-rank p99 values equal the
displayed maxima. For 15 windows the nearest-rank p99 ready count equals
the maximum. The remaining time excludes any future receiver, estimator,
controller, allocation and DMA interference. No final rate follows from
these measurements.

Equal nominal rates did not ensure a ready indication on every poll.
Independent clocks and changing phase are plausible contributors. A
single status bit cannot reveal how many conversions occurred before a
read. The 79 polls without readiness at 1 kHz do not count lost physical
samples. At twice the sensor rate, counts matched the nominal number of
updates, but the longest observed gap was still 3.00025 ms. Preserve
independent health deadlines and check sample age. Compare against an
external DRDY reference before choosing a trigger. The [paired DMA
experiment](dma.md) measures service costs with the same timer trigger.

### DRDY route to verify

The MPU-6500 package exposes INT on pin 12 (PS §4.1). RM §§4.19–4.21
describe `INT_PIN_CFG`, `INT_ENABLE` and `INT_STATUS`. With the current
`INT_ENABLE=0`, the ready bit is readable but does not drive an interrupt
on the pin. A future pulse test could use `RAW_RDY_EN=1` and active-high
50 µs pulses, clearing status on `INT_STATUS` reads. M table 101 and B
p. 2 give D2/P0.10, GPIO IRQ line 2 with MUX=1. See the [EPIC
experiment](epic.md) for the mux shadow and interrupt handling.

The chip pinout cannot establish whether this GY-91 exposes INT. The
[current virtual update path](freshness.md) requires only SPI. For an
optional external reference, inspect
the module and verify continuity with power removed. Establish the I/O
voltage and ownership of D2 before connecting. First count known external
pulses independently of the GPIO latch. Then compare DRDY edges, SPI
completion and status reads over the same interval. Until that fixture
exists, keep the external interrupt disabled.

Raw logs remain local. The SHA-256 digests below identify
`2026-12-25-final-<environment>.log` in table order.

```text
c48d7507f12485ab7756026f0914a1c2165eebbf566564537bb8d19b44f386a7
f17b80abd840925f6eafbd3d9eddd39c1030d402995b97db38596d0781ecf74b
8738a0faa8e7f7968f28bb1bd6756685ac8712a62d14d7fd48432dcd22b016d6
```

## Reproduction

From `firmware/runtime-lab` with the [vendor bundle](../../docs/development/environment.md):

```sh
sdk="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}/packages/framework-mik32v2-sdk"
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared -isystem "$sdk/shared/periphery" tests/acquisition.c -o /tmp/bf-acquisition
/tmp/bf-acquisition
pio run -e mpu-probe -e imu-500 -e imu-1000 -e oversample-1000
python tests/check_elf.py mpu-probe imu-500 imu-1000 oversample-1000
```

Follow the [USB procedure](README.md#board-capture). After the read-only
probe, upload one profile at a time. Example for `imu-1000`:

```sh
python tests/bench.py imu-1000 imu-1000.log --groups 5 --capture /dev/ttyUSB0
python tests/bench.py imu-1000 imu-1000.log --groups 5
```

## Capture provenance

SHA-256 computed during the 2026-12-26 audit from retained local files.
These hashes establish a comparison point from the audit onward.
The probe contains ten responses with `id=112 error=0`. Replaying each
other file with `python tests/bench.py PROFILE FILE --groups 5` verified
15 windows per profile on the host.

```text
76bc11271eefd4e37a43467c91f0a31126d7703e591be2ededd86390f4df8cde  2026-12-25-mpu-probe.log
0ab6be9de06fba806541b8d447f652dcfbe9f5dd3ddb74fa461993b4398180c2  2026-12-25-imu-500.log
3d1ba5043bbf9a4fa3cc9136d4724aca5374a56b118c21bb7c3a942c9e95e7b2  2026-12-25-imu-1000.log
90f565e44ed5c3a275e7662793efc000b7741bd863bc1ebb5c0e2443b0a14d75  2026-12-25-oversample-1000.log
```

## Failure handling

`FAULT` identifies setup failure. Runtime `error` latches the first fault;
further transfers stop until reset. Interpret codes in hexadecimal after
converting the decimal report. Check `0x01` for overflow, `0x02` for
mode failure, `0x40` for underflow, `0x100` for timeout, `0x200` for an
unexpected RX byte, `0x400` for wrong identity, `0x800 | register` for
readback failure and `0x1000 | status` for unexpected sensor status.
Inspect P1.3 and D10 first for `MODE_FAIL`. For incorrect identity verify
the supply, selects and signal order before retrying. The probe alone
reinitializes the bus after errors.

The [host model](tests/acquisition.c) checks FIFO credits, timeout across
counter wrap, excess RX, fault reporting, identity gating, readback,
all 256 status values and signed axis extraction. Its first version
advanced the emulated RX data before the sampled status was consumed.
The mock now preserves the byte associated with that snapshot. The model
does not validate physical fault timing or recovery.
