# Deferred ideas

## Firmware architecture

The [first-flight plan](../development/flight-roadmap.md#current-checkpoint)
sets priorities. The proposed board measurement before splitting the
GY-91 driver belongs to the [earlier refactor](../historical/refactor-superloop.md).

## Component diagnostics

- [ ] Add optional CSV output to the existing module testers.
- [ ] Build a Bearflight desktop viewer for live diagnostic data.

## GitHub Actions — deferred

Revisit automation once the project layout and local build steps are stable.
Start with the checks that save the most manual work.

- [ ] `build.yml` — build the standalone PlatformIO examples.
- [ ] `format.yml` — check C formatting with `clang-format`.
- [ ] `docs.yml` — check Markdown links and referenced files.
- [ ] `release.yml` — package tagged releases and generate SHA-256 checksums.
