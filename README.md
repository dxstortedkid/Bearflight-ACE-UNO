# Bearflight ACE UNO · Historical application

This branch preserves the 500 Hz application for the Elbear ACE UNO.
For current development open [Flight Core](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/flight-core).

Start at [main.c](firmware/main/src/main.c). Build from the repository root:

```sh
pio run -d firmware/main -e mik32v2
```

Keep ESCs, the propulsion supply and the receiver disconnected. This
generation can initialize physical outputs. Building does not flash the
board. The uploader is installed separately.

dxstortedkid · [GPL-3.0-only](LICENSE)
