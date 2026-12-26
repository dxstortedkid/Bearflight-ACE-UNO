# Project documentation

## Flight Core

| I want to… | Start here |
| --- | --- |
| Resume development | [Current checkpoint](development/flight-roadmap.md#current-checkpoint) → [F1–F7 acceptance criteria](development/flight-roadmap.md#delivery-order) |
| Follow a sensor reading | [Architecture](../ARCHITECTURE.md) → [modules and profiles](../firmware/flight-core/README.md#modules-and-build-variants) |
| Understand a design choice | [Decisions](decisions/README.md) → [MIK32 study](development/irq-study.md) · [receiver options](development/receiver-options.md) |
| Check a result | [Evidence by revision](verification/README.md) → [technical milestones](development/irq-roadmap.md) · [Runtime Lab](../firmware/runtime-lab/) |
| Build locally | [Development environment](development/environment.md) · [Flight Core reproduction](../firmware/flight-core/README.md#reproduction) · [API and graphs](../ARCHITECTURE.md#generated-reference) |
| Review open risks | [Qualification checklist](development/flight-roadmap.md#qualification-before-flight) · [deferred work](future-plans.md) |

## Target hardware

| Item | Specification |
| --- | --- |
| Board | Elbear ACE UNO v1.1.0 |
| MCU | MIK32 Amur (К1948ВК018 / K1948VK018) |
| Architecture | 32-bit RISC-V |
| Flash memory | 8 MB |

See the BSP [hardware profile](../libraries/elbear-ace-uno-bsp/docs/hardware.md) and [pinout](../libraries/elbear-ace-uno-bsp/docs/pinout.md).

## Earlier work and references

Refactor Superloop (formerly `refactor/app`) has its own [architecture record](development/architecture.md),
[500 Hz timing study](development/mik32-execution.md) and [control simulation](../firmware/main/rate_control.md).
Only the separate `v4.6` snapshot has historical flight evidence.

The [research report](research.md) consolidates experimental methods, measurements, numerical checks, limitations and reproduction procedures across firmware revisions.

Browse the [original Russian reference notes](reference/) for the board, MIK32 SDK and v4.6 firmware.

Shared board references and project history belong here. Each firmware project keeps its own guide alongside its source: [main application](../firmware/main/) or [component tests](../firmware/component-tests/). Use the [guide template](firmware-template.md) for new projects.

## Versioning

| Snapshot | Tag format | Distribution |
| --- | --- | --- |
| Original flight-tested firmware | `v4.6` | Source snapshot before refactoring |
| Superloop or Flight Core checkpoint | `<generation>/baseline-YYYY-MM-DD` | Annotated source tag; record the tested scope |
| Qualified firmware | `vX.Y.Z` | GitHub Release, identify generation |
| Firmware release candidate | `vX.Y.Z-rc.N` | GitHub pre-release |
| [Elbear ACE UNO BSP](../libraries/elbear-ace-uno-bsp/) | `bsp/vX.Y.Z` | Independent library release |
| Independently versioned component test | `tests/<name>/vX.Y.Z` | Project-specific tag |

For a matching guide, select the same tag on GitHub and open the project's `README.md`. Attach binaries, archives and SHA-256 checksums to the release. Include the board revision and a summary of changes in the release notes.

Use the [branch names](../README.md#firmware-generations) as generation
identifiers. `flight-core` is the default. `main` preserves earlier work.
Branch from the selected generation and return reviewed changes to that
same branch. Transfer individual fixes only after checking compatibility.
Preserve `v4.6` and all baselines. If another checkpoint is needed on the
same day append `-2`, `-3`, etc. Never move an existing tag.

Keep published version numbers unique across generations. Increment
major for incompatible interfaces, minor for compatible features and
patch for fixes. Identify the exact source, hardware and validation level.
Only a completed [F7](development/flight-roadmap.md#delivery-order) can
support a Flight Core flight release.

## Project assets

Store logos and project photographs in [assets](assets/). Keep images specific to one firmware guide beside that guide.
