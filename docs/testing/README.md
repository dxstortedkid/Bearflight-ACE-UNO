# Check a change

From the project root, with Python 3.9+, Git, a C11 compiler with UBSan
and [PlatformIO](../getting-started/README.md):

```sh
python tools/check/check.py all
```

This checks documentation links, runs the [C fixtures](../../tests/),
builds the seven firmware profiles and inspects their ELF files.
See [individual checks](../../tools/check/README.md) for Doxygen,
Graphviz, Mermaid and tool requirements.

## Limits

Static SRAM placement and the interrupt frame do not establish maximum
stack use. Stack qualification, peripheral behavior across resets and
independent shutdown require separate hardware checks with passive loads.
Host tests do not authorize propulsion or flight.
