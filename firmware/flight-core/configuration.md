# Elbear target and persistent settings

> **Flight Core · USB bench.** [Architecture](../../ARCHITECTURE.md) · [Evidence by revision](../../docs/verification/README.md) · [Open checks](../../docs/plans/README.md)

dxstortedkid · GPL-3.0-only · 2026-12-26 · [Flight Core](README.md)

## Scope and ownership

The `core-config` profile runs the sensor loop and USB console on the
Elbear ACE UNO rev. 1.1.0, with the application linked for SPIFI. Keep
the receiver, ESCs and propulsion supply disconnected. Do not use this
profile with a different EEPROM layout or existing data in the selected
rows. The six other profiles retain fixed parameters and omit the EEPROM
driver and save path.

The [target](src/targets/elbear.h) assigns a hardware identifier and
reserves USART0, SPI1 including NSS input, and both GY-91 chip selects.
The [board binding](src/board/elbear_core.h) checks the masks against
the BSP. The route check distinguishes unavailable drivers from pin
collisions: D7 can carry USART1 RX, while D8 TX conflicts with BMP CS.
Only the current wiring is implemented. No setting can enable the radio
or motors. Porting requires a reviewed binding, memory allocation, target
identifier and new bench tests.

The [Elbear user area](../main/settings.md#memory-and-failure-handling)
starts at byte offset `0x1C00`. The two Flight Core pages occupy
`0x1E00–0x1E7F` and `0x1E80–0x1EFF`. The earlier accelerometer profile
retains `0x1F00–0x1FFF`. No migration is attempted. Blank data alone
cannot establish that another application has relinquished a page.

## Commands

Use the [console procedure](console.md#operation) with `core-config`.
At startup the validated **active** settings are copied to a **pending**
RAM snapshot. Edits affect only that snapshot. A reset discards unsaved
changes. Sensor acquisition continues using the boot values.

| Command | Effect |
| --- | --- |
| `target` | Report the selected board, IMU, select pins and disabled interfaces |
| `config` | Show schema, storage state, generation, storage write eligibility and both snapshots |
| `get tau`, `get yaw` | Read one pending value |
| `set tau 3500` | Stage gyro filter time constant in µs, integer 0–10000, default 2000; zero bypasses smoothing |
| `set yaw 90` | Stage XY rotation in degrees: 0 (default), 90, 180 or 270 |
| `diff` | Per-field flags for pending differences from boot |
| `defaults` | Stage both defaults |
| `save` | Check eligibility and request confirmation if changed |
| `confirm` | Commit a pending save within 5,000 releases and halt until reset |

Use exact lowercase names and unsigned decimal values. Invalid edits
leave the pending values unchanged. The rotation maps `(x,y)` to
`(-y,x)`, `(-x,-y)` or `(y,-x)` respectively, with Z unchanged and
negation of −32768 saturated to 32767. It applies to both vectors before
gyro filtering. This is a fixed mounting transform; it provides no heading
estimate. The time constant range is a bench input limit.

Read `config` and `diff` before `save`. Wait for the prompt, then send
`confirm` as the next command. Another nonempty command, a malformed
line or timeout cancels confirmation. Unchanged settings skip the write.
The console assumes a trusted local operator. Confirmation prevents an
accidental single command; it provides no authentication.

Saving requires the inhibited state, disabled output authority, no active
or latched faults, zero grants and a writable store. The checks run at
request, confirmation and entry into maintenance. EEPROM programming can
exceed a 1 ms release. A confirmed attempt stops dispatch and masks
interrupts, rereads both pages, writes the alternate page, then reopens
the store for verification. Keep power connected. Wait for
`saved verified; reset` or `save failed; reset` before resetting and
checking `config`. The loop remains stopped in either case.

## Storage and recovery

The [record](src/storage/store.c) consists of 32 little-endian 32-bit
words. Words 0–4 contain `BFC1` (schema 1), target ID `0x01100001`,
generation, time constant and yaw. Words 5–30 must be zero. Word 31
holds CRC-32/ISO-HDLC over the first 124 bytes. An independent Python
check uses `zlib.crc32`. The checksum detects accidental damage. There
is no automatic migration or repair.

| `store` | Boot behavior | Storage write eligibility |
| ---: | --- | --- |
| 0 | Read failure, keep defaults | Locked |
| 1 | Each row uniformly zero or `0xFF`, use defaults | Eligible |
| 2 | One valid record and one blank, or two consecutive generations; load newest | Eligible |
| 3 | One valid record and one unrecognized row; recover valid record | Locked |
| 4 | Unknown contents without a valid record, or ambiguous generations; use defaults | Locked |

The initial changed save uses slot 0, generation 1. Later saves alternate
rows. Generation comparison uses unsigned subtraction across wrap.
The [backend](src/storage/eeprom.c) accepts only slot 0 or 1. It uses
single-row operations, ECC, SDK timing calculation at the checked 32 MHz
clock and an APB read with AHB comparison. See the [hardware sources](../../docs/architecture/irq-study.md#hardware-evidence)
(M pp. 236–240; E §2.1). SDK 0.3.0 issues `EEPROM_AHB_READ_FIX()`
after APB transfers: two distinct AHB reads avoid stale data from the
previous address. No application or trap code executes from EEPROM.

## Verification

From `firmware/flight-core`, with the [pinned packages](../../docs/development/environment.md):

```sh
pio run -e core-config
python ../runtime-lab/tests/check_elf.py core-config
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared -DCORE_CONFIG=1 '-DCORE_PROFILE="host"' tests/config.c src/diagnostics/cli.c src/config/session.c src/storage/store.c -o /tmp/bf-config
/tmp/bf-config
cc -std=c11 -O2 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -fno-sanitize-recover=all -Isrc -I../shared -DCORE_CONFIG=1 tests/service.c src/sensors/imu.c -o /tmp/bf-config-imu
/tmp/bf-config-imu
```

The [store and parser test](tests/config.c) checks staging, invalid input,
save inhibition, cancellation, timeout, generation wrap, stale snapshots,
read/write failures and unknown records. In the host model, flip each of
1,024 bits of the newer record separately, then test 128 prefix lengths
from zero to 127 bytes after a simulated erase. The earlier valid record
must remain readable. The [IMU test](tests/service.c) checks all four
rotations, signed extrema and the zero-time-constant seed and bypass.

### Board procedure

Only repeat on a dedicated USB bench after confirming ownership of both
zero-filled rows and backing up the user area. Read offsets `0x1C00`
through `0x1FFF` twice, compare and retain the original 1,024 bytes.
Use the [upload procedure](../../libraries/elbear-ace-uno-bsp/examples/blink/#upload-over-usb)
and serial resets. Log only complete CRLF responses in order, without
local echo. Each boot starts with `version`, `target`, `config`, `save`
(unchanged), three `sensors` queries and a checkpoint consisting of
`status`, `tasks`, `faults`, `resources`.

1. With empty pages, send `set tau 10001`, `set yaw 360`, `set yaw -1`,
   `set rx 1`, `set esc 1`. Expect five rejections. Then send `set tau 0`,
   `set yaw 90`, `save`, `get yaw`, `confirm` (cancelled), `get tau`,
   `config`, `diff`. Repeat the checkpoint. Use `save`, `confirm`, wait
   for verification and reset.
2. With generation 1 loaded, compare gyro and filter axes. Send `defaults`,
   `config`, `diff`, repeat the checkpoint, then `save`, `confirm` and
   reset after verification.
3. With generation 2 loaded, finish with `diff`. Read the user area
   independently and compare both records and every neighboring byte.
   The local cleanup fixture checked both expected record patterns
   before restoring the original zero pages. It had no general erase
   command. Read the area again and compare with the original backup.

The [offline checker](tests/config_record.py) performs no device access.
Omit `--images` to validate the response sequence alone. EEPROM dumps
and serial captures stay local.

```sh
python tests/config_record.py 2026-12-26-config.log --images before.bin config-after.bin config-clean.bin
```

## Elbear measurements

Revision `5220ab7`, OSC32M, unit bus divisors, 1 kHz foreground,
115200 baud. All 62 responses matched the expected sequence.

| Boot | Active tau (µs) | Yaw (°) | Last task tick | CLI peak (µs) | Finish peak (µs) |
| --- | ---: | ---: | ---: | ---: | ---: |
| Blank | 2000 | 0 | 4303 | 84 | 514 |
| Generation 1 | 0 | 90 | 4066 | 76 | 501 |
| Generation 2 | 2000 | 0 | 3566 | 80 | 505 |

All checkpoints reported state 2, block 14, zero grants, no late or
skipped dispatches, no budget violations and no RX errors or drops.
These peaks cover normal dispatch through the last snapshot on each
boot. Maintenance programming is outside the timing measurement.
The first acceleration XY pair on each boot was `(-1338,2450)`,
`(-2443,-1344)` and `(-1335,2431)` counts respectively. This is
consistent with the selected transforms on a stationary board. All
nine gyro components in the three bypass snapshots matched their
corresponding filter outputs.

The first independent dump attempt stopped because rebuilding the
cleanup fixture removed the separate reader HEX. Rebuilding both
environments together recovered the identical reader image. The
second attempt verified both rows against independently generated
records, including CRCs `0x5B682CA6` and `0xD9BD8729`. All other
user bytes were unchanged. The final dump matched the pretrial image.
The `imu-1000` diagnostic passed 6,000 transfers after final restoration.

The maintenance image used 5,584 static SRAM bytes through `_end`,
including 4,096 bytes of copied code. ELF text plus initialized data
was 11,424 bytes. The trap retained a 32-byte frame and six saved
registers. All six earlier HEX images remained byte-identical.
Stack high-water usage, cold startup, electrical faults and loss of
power during programming remain untested. The truncation model does
not predict the physical bit pattern after a supply interruption.

Local evidence, SHA-256:

```text
before.bin                           7762306e8fe8397772b46d75f2c49a2804d1560e09c8debba8cb671dbaf8d518
config-after.bin                     555361f1529c82306dcb90662361a1bdaa9ba14cd9282521f81cd045af70527e
config-clean.bin                     7762306e8fe8397772b46d75f2c49a2804d1560e09c8debba8cb671dbaf8d518
2026-12-26-config.log                dba72197d1ccc3b30579eaae634818f1b937d834987443fde33322ca7d14b8fe
2026-12-26-config-probe-restore.log  304b57dbbdeefc2aaddba571d6732f4a28dd4cab031de32734ded317aae462d9
2026-12-26-config-restore.log        191e3dd818f1858c95a006d59d76787eba0ce6a318fe6356afa9ba277c85fe1b
2026-12-26-config-clean-restore.log  54286e7e9e0b8ab22ff0b213991423358eb2d4c67bbb41081b5554abe414382e
```
