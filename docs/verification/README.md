# Flight Core · evidence by revision

dxstortedkid · GPL-3.0-only · [Architecture](../../ARCHITECTURE.md) · [Current checkpoint](../development/flight-roadmap.md#current-checkpoint)

## Elbear USB bench · 26 December 2026

Each revision below identifies the code tested on Elbear ACE UNO v1.1.0.
Follow the report for the procedure, full results, limitations and capture
hashes. The raw serial records stay local.

| Tested revision | Profile and scope | Observation | Report |
| --- | --- | --- | --- |
| `17f3334` | `core`, SRAM scheduler, before supervision | 60,000 checks; 59,523 filter steps; 479 µs peak finish | [Timing](../../firmware/flight-core/runtime.md#elbear-measurements) |
| `1c59404`, `e85138c` | Normal, fault and load; two supervisor placements | 160,000 checks across six runs; zero permission grants. Normal SRAM run: 513 µs peak finish | [Supervision](../../firmware/flight-core/safety.md#elbear-measurements) |
| `61c722b` | Three `core-cli` profiles | 32 responses each after fixing the EPIC clock. Load run: 22 deferrals, 825 µs peak finish | [USB](../../firmware/flight-core/console.md#elbear-measurements) |
| `5220ab7` | `core-config` | Two saves, three boots, 62 expected responses. EEPROM restored after testing | [Settings](../../firmware/flight-core/configuration.md#elbear-measurements) |

Peak finish measures elapsed time from scheduled release. These finite
runs have different workloads. The settings trial excludes offline writes
from dispatch timing. `362330a` records that trial; `5220ab7` is its firmware revision.

## Host checks and replay

For isolated lab trials use the [experiment index](../experiments/README.md).
The [Refactor Superloop recordings](../historical/research.md#recording-register)
belong to the separate 500 Hz application.

| Question | Procedure |
| --- | --- |
| Can the sensor service, scheduler and safety logic handle simulated inputs? | [C tests and ELF inspection](../../firmware/flight-core/README.md#reproduction) |
| Does the parser handle partial input and queue pressure? | [Console tests](../../firmware/flight-core/console.md#reproduction) |
| How are settings validated and recovered? | [Storage and IMU tests](../../firmware/flight-core/configuration.md#verification) |

From `firmware/flight-core`, given a local capture directory in `CAPTURES`,
replay all four records without opening a device. The earlier scheduler
format predates supervision and requires `--runtime`:

```sh
python tests/check.py core "$CAPTURES/2026-12-26-sram-core.log" --runtime
python tests/check.py core "$CAPTURES/2026-12-26-safety-ram-core.log"
python tests/console.py core-cli-load "$CAPTURES/2026-12-26-epic-core-cli-load.log"
python tests/config_record.py "$CAPTURES/2026-12-26-config.log"
```

Replay checks recorded behavior. The final command verifies the serial
session only. Independent byte comparisons require the original EEPROM
dumps, which are no longer available.

## Flight evidence

**No Flight Core flight recorded.** Zero virtual grants show bench
inhibition. Physical shutdown, pilot control and repeatable flight require
[separate qualification](../development/flight-roadmap.md#qualification-before-flight).
The [v4.6 flight record](../../README.md#releases) belongs to an earlier image.
