# Device-free checks

dxstortedkid · GPL-3.0-only · [Flight Core](../../README.md) · [Testing](../../docs/testing/README.md)

From the `flight-core` repository root:

```sh
python tools/check/check.py all
```

Requires Python 3.9+ with assertions, Git, a C11 `cc` with UBSan, and
[PlatformIO with MIK32 packages](../../docs/getting-started/README.md).
`pio` is located on PATH or in `$PLATFORMIO_CORE_DIR/penv/bin` (default
`~/.platformio`). The first build may download missing packages. Use `CC`
for a different host compiler executable. The runner stops at the first
failed command. It never requests an upload or opens a device.

| Step | Scope |
| --- | --- |
| `all` | Runs `links`, `host` and `build` in order. |
| `links` | Checks local inline Markdown links and images, including URL-encoded paths and fragments on Markdown ATX headings. Reports file and line. |
| `host` | Builds and runs six C fixtures in temporary storage: service, scheduler, supervisor, CLI, settings and service with settings. |
| `build` | Builds each explicit environment in `platformio.ini`, then runs the [ELF checker](check_elf.py) on all profiles together. |
| `api` | Generates the Doxygen reference with Graphviz. Requires a fresh HTML index and call graphs before copying output to `build/doxygen/`. |
| `mermaid` | Runs `links` and parses each fenced Mermaid diagram. Reports the source and opening line on syntax failure. |

`static` in the ELF report spans SRAM through `_end`, including `ram_text`
and alignment. `frame` is the linked handler's stack frame. Measuring
maximum stack use requires a board test. See the [memory map](../../docs/architecture/memory.md).
PlatformIO uses incremental builds under each project's `.pio/`.

## Documentation checks

`links` uses tracked and non-ignored untracked Markdown files. It skips
fenced examples and external URLs. Its heading rules cover the repository's
current style. Reference-style links, raw HTML, nested parentheses in paths,
and full GitHub rendering are outside its scope.

Use the optional tools separately. Tested with Doxygen 1.13.2, Graphviz
16.1.3 and Node.js with Mermaid 11.17.2 and jsdom 26.1.0. Put `doxygen`
and `dot` on PATH. Set `MERMAID_DIR` to an external directory containing
the installed Node packages. The checker installs no packages.

```sh
python tools/check/check.py api
MERMAID_DIR=/path/to/node-project python tools/check/check.py mermaid
```

Open `build/doxygen/index.html` locally. Generation merges into existing
output; use a clean output directory for distribution. Parsing Mermaid
checks syntax only. No step establishes board timing or flight readiness.
