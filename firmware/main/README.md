# Bearflight v4.6

This is the original MIK32 UAV Flight Stack v4.6 flown by [@dxstortedkid](https://github.com/dxstortedkid) on the Elbear ACE UNO rev. 1.1.0 (8 MB). The `v4.6` tag preserves the source before refactoring.

The [C sources](src/), [headers](include/) and [PlatformIO configuration](platformio.ini) retain their original contents and comments. The custom upload command references a local Elbear uploader bundle that is not included in this snapshot.

To verify the 17 original files on Linux, run `sha256sum -c SHA256SUMS` from this directory at tag `v4.6`.

See the [v4.6 technical notes in Russian](../../docs/reference/mik32-uav-flight-stack-v4.6/) and [development environment](../../docs/development/environment.md).
