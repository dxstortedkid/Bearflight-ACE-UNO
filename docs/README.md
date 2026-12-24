# Project documentation

## Target hardware

| Item | Specification |
| --- | --- |
| Board | Elbear ACE UNO v1.1.0 |
| MCU | MIK32 Amur (К1948ВК018 / K1948VK018) |
| Architecture | 32-bit RISC-V |
| Flash memory | 8 MB |

See the BSP [hardware profile](../libraries/elbear-ace-uno-bsp/docs/hardware.md) and [pinout](../libraries/elbear-ace-uno-bsp/docs/pinout.md).

## Where to find a guide

Start with [Development environment](development/environment.md) to install the MIK32 SDK and build the first example.

Use the [firmware architecture roadmap](development/architecture.md) to resume the refactor, review the module boundaries and reproduce the development baseline.

The [research report](research.md) consolidates experimental methods, measurements, numerical checks, limitations and reproduction procedures across firmware revisions.

Browse the [original Russian reference notes](reference/) for the board, MIK32 SDK and v4.6 firmware.

Shared board references and project history belong here. Each firmware project keeps its own guide alongside its source: [main application](../firmware/main/) or [component tests](../firmware/component-tests/). Use the [guide template](firmware-template.md) for new projects.

See [Future plans](future-plans.md) for deferred work.

## Versioning

| Snapshot | Tag format | Distribution |
| --- | --- | --- |
| Original flight-tested firmware | `v4.6` | Source snapshot before refactoring |
| Stable main firmware | `vX.Y.Z` | GitHub Release |
| Main firmware release candidate | `vX.Y.Z-rc.N` | GitHub pre-release |
| [Elbear ACE UNO BSP](../libraries/elbear-ace-uno-bsp/) | `bsp/vX.Y.Z` | Independent library release |
| Independently versioned component test | `tests/<name>/vX.Y.Z` | Project-specific tag |

For a matching guide, select the same tag on GitHub and open the project's `README.md`. Attach binaries, archives and SHA-256 checksums to the release. Include the board revision and a summary of changes in the release notes.

## Project assets

Store logos and project photographs in [assets](assets/). Keep images specific to one firmware guide beside that guide.
