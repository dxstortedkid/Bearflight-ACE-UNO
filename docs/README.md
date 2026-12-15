# Project documentation

## Target hardware

| Item | Specification |
| --- | --- |
| Board | Elbear ACE UNO v1.1.0 |
| MCU | MIK32 Amur (К1948ВК018 / K1948VK018) |
| Architecture | 32-bit RISC-V |
| Flash memory | 8 MB |

## Where to find a guide

Shared board references and project history belong here. Each firmware project keeps its own guide alongside its source: [main application](../firmware/main/) or [component tests](../firmware/component-tests/). Use the [guide template](firmware-template.md) for new projects.

## Versioning

| Snapshot | Tag format | Distribution |
| --- | --- | --- |
| Original competition entry | `contest-original` | Source snapshot before refactoring |
| Stable main firmware | `vX.Y.Z` | GitHub Release |
| Main firmware release candidate | `vX.Y.Z-rc.N` | GitHub pre-release |
| Independently versioned component test | `tests/<name>/vX.Y.Z` | Project-specific tag |

For a matching guide, select the same tag on GitHub and open the project's `README.md`. Attach binaries, archives and SHA-256 checksums to the release. Include the board revision and a summary of changes in the release notes.

## Project assets

Store logos and project photographs in [assets](assets/). Keep images specific to one firmware guide beside that guide.
