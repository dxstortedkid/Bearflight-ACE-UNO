# Project documentation

**Start here:** [current Flight Core checkpoint](development/flight-roadmap.md#current-checkpoint)
→ [implementation](../ARCHITECTURE.md) → [measured results](verification/README.md).

| Scope | How to read the records |
| --- | --- |
| [Flight Core](../firmware/flight-core/) | Integrated USB bench firmware. A result applies to the recorded revision and build profile. |
| [Experiments](experiments/README.md) | Isolated hardware trials and host models. Follow each report for its test conditions. |
| [Historical generations](historical/README.md) | The original v4.6 flew. The later 500 Hz refactor has separate bench and host records. |

## Flight Core

| I want to… | Start here |
| --- | --- |
| Resume development | [Current checkpoint](development/flight-roadmap.md#current-checkpoint) → [F1–F7 acceptance criteria](development/flight-roadmap.md#delivery-order) |
| Follow a sensor reading | [Startup](architecture/startup.md) → [one dispatch](architecture/dispatch.md) → [IMU and recovery](architecture/imu.md) |
| Inspect resources and ownership | [Memory map](architecture/memory.md) · [Module dependencies](architecture/modules.md) · [Profiles](../firmware/flight-core/README.md#modules-and-build-variants) |
| Understand a design choice | [Decisions](decisions/README.md) → [MIK32 study](architecture/irq-study.md) · [receiver options](hardware/receiver-options.md) |
| Check a result | [Evidence by revision](verification/README.md) · [Experiments by question](experiments/README.md) |
| Build locally | [Development environment](development/environment.md) · [Flight Core reproduction](../firmware/flight-core/README.md#reproduction) · [API and graphs](../ARCHITECTURE.md#generated-reference) |
| Review open risks | [Risk register and retests](plans/README.md) · [Deferred ideas](plans/deferred.md) |
| Record a change | [Documentation conventions](../CONTRIBUTING.md#engineering-records) · [Agent instructions](../AGENTS.md) |

## Target hardware

| Item | Specification |
| --- | --- |
| Board | Elbear ACE UNO v1.1.0 |
| MCU | MIK32 Amur (К1948ВК018 / K1948VK018) |
| Architecture | 32-bit RISC-V |
| Flash memory | 8 MB |

See [hardware ownership and wiring](hardware/README.md) for the BSP, current connections and proposed interfaces.

## Earlier work and references

Browse the [original Russian reference notes](reference/) for the board, MIK32 SDK and v4.6 firmware.

Use the [historical study index](historical/README.md) to locate earlier experiments and the [guide template](firmware-template.md) for new projects.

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
