# 4 · Where the firmware lives

[Atlas](../../ARCHITECTURE.md#architecture-atlas) · [IMU](imu.md) · [Next: dependencies](modules.md)

Flight Core · host ELF inspection at `110a18d` · MIK32 0.6.0,
SDK 0.3.0, GCC 13.2.0. All addresses below are hexadecimal. Ranges
include their start and exclude their end.

## Flash image and execution addresses

```mermaid
flowchart LR
    subgraph Flash [External flash through SPIFI]
        A[Startup and ordinary code]
        B[RAM code image]
        C[Initial data image]
    end
    subgraph RAM [16 KiB SRAM]
        D[Trap, scheduler, supervisor]
        E[Initialized globals]
        F[Zeroed globals]
        G[Stack grows down]
    end
    B -->|SmallSystemInit| D
    C -->|Startup copies| E
    A -->|Startup clears| F
```

`core` executes `_start` at `0x80000000`. The `.ram_text` image
occupies `0x800000a0–0x800007ac` in SPIFI and runs from `0x02000000`.
The ordinary `.text` starts at `0x800007b0`; `main`, `imu_poll` and
`imu_filter` remain there. The initialized data image starts at
`0x80001950`. The [startup sequence](startup.md) explains the copy order.

## SRAM map for `core`

| Start | End | Bytes | Contents |
| --- | --- | ---: | --- |
| `02000000` | `0200070c` | 1,804 | `.ram_text`; trap entry `020000c0`, handler `02000158`, scheduler and safety |
| `0200070c` | `02000710` | 4 | Alignment |
| `02000710` | `02000928` | 536 | `.data`, including initialized `app` with callbacks |
| `02000928` | `02000930` | 8 | Alignment |
| `02000930` | `02000938` | 8 | `.sdata` |
| `02000938` | `02000940` | 8 | Alignment |
| `02000940` | `02000954` | 20 | `.sbss`, including `sample_ready` and `published` |
| `02000954` | `02000960` | 12 | Alignment |
| `02000960` | `02000bd8` | 632 | `.bss`, including `imu`, `report` and timer schedule |
| `02000bd8` | `02003c00` | 12,328 | Interval from `_end` to nominal stack bottom, including linker boundaries |
| `02003c00` | `02004000` | 1,024 | Linker stack reservation, initial `sp` at the upper boundary |

The five occupied sections sum to **3,000 bytes**. The four alignment
gaps add **32 bytes**, so `_end − __RAM_TEXT_START__ = 3,032 bytes`.
The [build profiles](../../firmware/flight-core/README.md#modules-and-build-variants)
include different services. Use the same metric when comparing builds.

| Profile family | Copied code | Static span through `_end` | Space to nominal stack bottom |
| --- | ---: | ---: | ---: |
| `core`, `core-fault`, `core-load` | 1,804 B | 3,032 B | 12,328 B |
| `core-cli`, `core-cli-fault`, `core-cli-load` | 2,752 B | 4,152 B | 11,208 B |
| `core-config` | 4,096 B | 5,584 B | 9,776 B |

The linked handler reserves 32 bytes on entry in all seven builds.
That frame is only part of stack use. `_heap_end` is `0x02003bf0`;
the interval above is neither a heap allowance nor measured stack margin.
[F6](../plans/README.md) still requires stack high-water measurements.

## EEPROM offsets

These are byte offsets in a separate peripheral. Only `core-config`
uses pages `[0x1e00, 0x1e80)` and `[0x1e80, 0x1f00)`. The older
accelerometer records occupy `[0x1f00, 0x2000)`. A confirmed save
leaves the scheduler and requires reset. Review [ownership and recovery](../../firmware/flight-core/configuration.md#storage-and-recovery)
before hardware use.

## Reproduce the map

From `firmware/flight-core` with the [local toolchain](../development/environment.md)
on Linux. These commands build and inspect files without uploading.

```sh
profiles="core core-fault core-load core-cli core-cli-fault core-cli-load core-config"
for profile in $profiles; do pio run -e "$profile" || exit 1; done
python ../runtime-lab/tests/check_elf.py $profiles
bin="$HOME/.platformio/packages/toolchain-riscv/bin/riscv-none-elf"
elf=.pio/build/core/firmware.elf
"$bin-nm" -n "$elf"
"$bin-objdump" -h "$elf"
"$bin-objdump" -d -j .startup "$elf"
"$bin-objdump" -d --disassemble=SmallSystemInit "$elf"
sha256sum .pio/build/core/firmware.hex
```

Reference `core` HEX SHA-256:
`abbe160a2c599d325a982dfec9de3c40f37bc5df877b577504b1097cf168e46a`.
Reinspect section sizes and symbols after a build or toolchain change.
