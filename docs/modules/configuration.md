# Elbear target and persistent settings

[Module guide](README.md) · [Architecture](../../ARCHITECTURE.md)

## Scope and ownership

The `core-config` profile runs the sensor loop and USB console on the
Elbear ACE UNO rev. 1.1.0, with the application linked for SPIFI. Keep
the receiver, ESCs and propulsion supply disconnected. Do not use this
profile with a different EEPROM layout or existing data in the selected
rows. The six other profiles retain fixed parameters and omit the EEPROM
driver and save path.

The [target](../../src/targets/elbear.h) assigns a hardware identifier and
reserves USART0, SPI1 including NSS input, and both GY-91 chip selects.
The [board binding](../../src/board/elbear_core.h) checks the masks against
the BSP. The route check distinguishes unavailable drivers from pin
collisions: D7 can carry USART1 RX, while D8 TX conflicts with BMP CS.
Only the current wiring is implemented. No setting can enable the radio
or motors. Porting requires a reviewed binding, memory allocation, target
identifier and new bench tests.

The [Elbear user area](../architecture/memory.md#eeprom-offsets)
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

The [record](../../src/storage/store.c) consists of 32 little-endian 32-bit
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
The [backend](../../src/storage/eeprom.c) accepts only slot 0 or 1. It uses
single-row operations, ECC, SDK timing calculation at the checked 32 MHz
clock and an APB read with AHB comparison. See the [hardware sources](../hardware/README.md)
(M pp. 236–240; E §2.1). SDK 0.3.0 issues `EEPROM_AHB_READ_FIX()`
after APB transfers: two distinct AHB reads avoid stale data from the
previous address. No application or trap code executes from EEPROM.
