# Read-only USB diagnostics

> **Flight Core · USB bench.** [Architecture](../../ARCHITECTURE.md) · [Evidence by revision](../../docs/verification/README.md) · [Open checks](../../docs/plans/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-26 · [Flight Core](README.md)

This page covers `core-cli` and its fixtures. The separate
[maintenance profile](configuration.md) extends the same parser with
settings commands. Its EEPROM access requires a verified board layout.

## Operation

Build `core-cli` and follow the [USB upload procedure](../../libraries/elbear-ace-uno-bsp/examples/blink/#upload-over-usb)
for `.pio/build/core-cli/firmware.hex`. Use USB bench power only, with
the receiver, ESCs and propulsion supply disconnected. Open USART0 at
115200 8N1 with no flow control. Opening the port can reset the board.
Wait for startup, type `help` and press Enter. There is no banner, echo
or prompt. Enable local echo in the terminal if needed.

Send one command at a time and wait for its CRLF-terminated response.
Use lowercase ASCII, with no arguments, spaces or leading `>` character.
CR, LF and CRLF are accepted. Empty lines are ignored. Backspace and DEL
remove the last character. The line limit is 15 characters. An unknown
command returns `error unknown`. Invalid bytes, excessive length and
detected data loss invalidate the line through the next received delimiter
and return `error invalid`. After loss, send a newline to resynchronize
before retrying. There is no command to alter settings, reset fault
history, arm, change outputs or write memory.

| Command | Response |
| --- | --- |
| `help` | Command names |
| `version` | Firmware family, CLI protocol revision, board and build profile |
| `status` | Tick, state, preflight blocks, IMU validity, foreground load in permille, peak finish in µs, grants and progress |
| `tasks` | Health check count, task peaks in µs, deferred steps, skips, overruns, budget violations and peak finish |
| `health` | IMU phase, observation gate, validity, reads, updates, expiries, faults and rejections |
| `faults` | [State and masks](safety.md#state-and-masks), last sensor error and permission count |
| `sensors` | Validity, interval in µs, raw acceleration, raw gyro and smoothed gyro counts |
| `resources` | Linked static SRAM through `_end`, total SRAM, queue capacity, accepted bytes, dropped bytes and error events |

Use the [field definitions](README.md#reading-status) when interpreting
results. Each response reflects the foreground at command processing.
The current dispatch has yet to complete, so `done` normally trails
`tick` by one. RX counters are individual volatile reads and can change
between reads during a burst. `static_bytes` excludes dynamic stack use.

## Design and constraints

Determine whether interactive traffic can coexist with the 1 kHz
superloop, including sensor recovery and delayed background work. On
Elbear ACE UNO rev. 1.1.0, D0/P0.5 and D1/P0.6 route USART0 RX and TX.
At 115200 baud a ten-bit character occupies about 86.8 µs. A single
SPI transaction can exceed this interval. See the [serial model](../runtime-lab/serial.md)
and [hardware sources](../../docs/architecture/irq-study.md#hardware-evidence)
(M pp. 47–51, 152–155, 294; E §10.1 concerns synchronous USART1).

The [UART handler](src/platform/uart_irq.h) services one flags snapshot,
reads RXDATA on RXNE and writes observed error bits back to FLAGS.
The [ring](src/platform/console_rx.h) holds 64 entries. The non-nested
handler owns the producer index, the foreground owns the consumer index
and neither waits for the other. The producer marks the next accepted
byte after an error or overflow. This prevents a command spanning a
detected gap. `rx_error` counts observed error events; it cannot measure
how many bytes were lost in hardware.

The console owns the only enabled EPIC line. A 25th external entry
between timer interrupts disables external interrupts until reset.
This precaution bounds repeated requests. A future receiver requires
separate interrupt routing and isolation. USART1 remains disabled.

The [parser](src/diagnostics/cli.c) consumes at most 16 bytes and
prepares at most one response per admitted step (240 µs allowance).
While that response is pending, the foreground transmits at most one
byte per release (120 µs allowance) and leaves input in the ring.
At most 1,000 output bytes per second are possible. A sender that
pipelines queries can exhaust the queue. Both tasks are subject to
[scheduler admission](runtime.md#execution-order) after supervision.
The interrupt can still preempt a task. Idle-time interrupt costs are
outside the foreground load metric.

## Reproduction

Run from `firmware/flight-core` with the [pinned packages](../../docs/development/environment.md)
and Python 3.9+ with pyserial. The [host test](tests/cli.c) covers queue
index wrap, all byte values, snapshot consistency, editing, corruption,
command rejection and recovery after overflow.

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared '-DCORE_PROFILE="host"' tests/cli.c src/diagnostics/cli.c -o /tmp/bf-cli
/tmp/bf-cli
pio run -e core-cli -e core-cli-fault -e core-cli-load
python ../runtime-lab/tests/check_elf.py core-cli core-cli-fault core-cli-load
```

Upload the corresponding image before **each** capture. The two
[fixtures](README.md#reproduction) inject IMU faults or consume foreground
time. Close other serial tools first. Use a fresh path for each log.
Omit `--capture` for offline replay. Restore the selected non-injecting
firmware afterwards.

```sh
python tests/console.py core-cli cli.log --capture /dev/ttyUSB0
python tests/console.py core-cli-fault fault.log --capture /dev/ttyUSB0
python tests/console.py core-cli-load load.log --capture /dev/ttyUSB0
```

The [test](tests/console.py) waits five seconds after opening the port.
It checks all queries, rejection of `arm` and `save`, an embedded NUL
and overlength input. A single write of 32,768 `x` characters and LF
tests sustained reception while the parser can run. Next, `tasks`
followed immediately by 256 more characters deliberately exceeds the
queue while transmission owns the response buffer. The next newline
must produce one rejection. Twelve more `tasks` requests test recovery
and provide work across multiple load windows. The byte counts assume
an exclusive port and a fresh reset. Different USB packet timing may
change the overflow count; the checker requires the measured pattern.

## Elbear measurements

The first normal image timed out on `version` with zero captured bytes.
Inspection found that EPIC register setup omitted the clock enable.
`CLK_APB_M_SET` resets to `0x89`, leaving EPIC bit 1 clear (M p. 294).
Enabling that clock before touching the masks was the only firmware
change for the repeat. All three profiles then responded. Retain the
real startup query in addition to the host parser and linked ISR tests;
neither software check exercises the clock gate.

Revision `61c722b`, one serial reset per profile, 32 MHz nominal clock,
SPI-only GY-91 harness, 1 kHz foreground. Each capture comprised 32
responses. The final `tasks` response provides the task and deferral
counters; the following `status` provides the tick and peak finish.

| Profile | Status tick | CLI peak (µs) | TX peak (µs) | Finish peak (µs) | Deferrals |
| --- | ---: | ---: | ---: | ---: | ---: |
| `core-cli` | 9453 | 68 | 49 | 481 | 0 |
| `core-cli-fault` | 9462 | 59 | 49 | 479 | 0 |
| `core-cli-load` | 9484 | 59 | 49 | 825 | 22 |

No skipped releases, overruns, budget violations or permission grants
were reported. In the fault profile, sensor service had recovered by
the first query. Both fault responses showed `active=0 latch=3 hist=3`
and state 5. This run checks retention after recovery. See the separate
[supervisor trial](safety.md#elbear-measurements) for observations during
the fault itself.

Each profile accounted for 32,872 accepted bytes before the overflow
test, with zero drops. The final totals were 33,046 accepted and 192
dropped, matching 33,238 bytes sent. All three reported `rx_error=0`.
The 192 discarded bytes equal the deliberate 256-byte burst less the
64 free slots. The invalid line was rejected and subsequent requests
succeeded. No external trace establishes exact inter-byte spacing,
electrical fault behavior or worst-case interrupt latency. The interrupt
cutoff and a physical UART overrun were not deliberately triggered.

Static SRAM rose from 3,032 bytes in `core` to 4,152 bytes in `core-cli`,
including copied code growing from 1,804 to 2,752 bytes. ELF text plus
initialized data rose from 7,012 to 8,020 bytes. The trap remained a
leaf with six saved registers and a 32-byte frame. Stack high-water
usage is unmeasured. All three periodic HEX files matched the preceding
revision byte for byte. The `imu-1000` diagnostic was restored after
the unsuccessful attempt and again after the successful series. Each
restoration passed 6,000 further sensor transfers.

Local `2026-12-26-<name>.log` records, SHA-256:

```text
usb-core-cli        e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855
usb-restore         5454b33b78fa5c86b7ed392100651761fb8077035f4a06e3e46c027058bcb44b
epic-core-cli       5cd78a22d5e1682f3d09c075b63a4b01dd21382152fbea9285e95f6adca553a5
epic-core-cli-fault e5fefe25977cda98baa62d71424448d5f3df89691ee654ae8f9c732c28553966
epic-core-cli-load  51c4e24363d82aacfcdc9bef4f38940b424d5d44d1e583813ba5c2c9959110c4
epic-restore        cdce0d5414afbd89100c191601c5bb70a76a672ffda8030870ebc5e53f17a4a3
```
