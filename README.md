# Bearflight ACE UNO · Refactor Superloop

This branch preserves the 500 Hz application for the Elbear ACE UNO.
For current development open [Flight Core](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/flight-core).

Start at [main.c](firmware/main/src/main.c). Build from the repository root:

```sh
pio run -d firmware/main -e mik32v2
```

Keep ESCs, the propulsion supply and the receiver disconnected. This
generation can initialize physical outputs. Building does not flash the
board. The uploader is installed separately.

The default profile uses a receiver stub. `mik32v2-calibrated`,
`mik32v2-vertical` and `mik32v2-record` require a local
`firmware/main/include/accel_profile_local.h` defining
`BEARFLIGHT_ACCEL_PROFILE` as a brace initializer for the
[accelerometer profile](firmware/main/include/accel.h) from your own sensor.
These profiles intentionally fail to build when the header is absent.
Never commit the header or reuse another sensor's calibration.

dxstortedkid · [GPL-3.0-only](LICENSE)
