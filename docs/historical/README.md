# Earlier firmware generations

[Documentation](../README.md) · [Active Flight Core architecture](../../ARCHITECTURE.md) · [Generation map](../../README.md#firmware-generations)

## Legacy Superloop

The [v4.6 source and checksums](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/v4.6/firmware/main)
preserve the original application flown by dxstortedkid. See the
[original Russian notes](../reference/mik32-uav-flight-stack-v4.6/).
Maintain it on `legacy-superloop`.

## Refactor Superloop

`refactor/app` in old reports refers to the work now maintained on
`refactor-superloop`. The [fixed source snapshot](https://github.com/dxstortedkid/Bearflight-ACE-UNO/tree/2d3b17c9fe8d02279b2b8c58ce31b28beeab167af171eda7aeb064360f18296e/firmware/main)
preserves the study code and tools. The [local copy](../../firmware/main/)
allows offline replay from this branch. Its 500 Hz loop and sensor ranges
differ from Flight Core. Flight validation remains open for the refactor.

| Topic | Evidence and scope |
| --- | --- |
| [Architecture history](refactor-superloop.md#completed-checkpoints) | Implementation revisions, resource use and outcomes by change |
| [500 Hz execution](mik32-execution.md) | Compiled application at `c2b3922`; deadline, receiver service and sample age |
| [Research synthesis](research.md) | Bench observations, synthetic cases, [recording hashes](research.md#recording-register) and reproduction |
| [IMU](../../firmware/main/imu.md) · [gyro filters](../../firmware/main/gyro_filters.md) | Stationary recordings, warm-up, calibration and spectral replay |
| [Settings](../../firmware/main/settings.md) · [vertical estimator](../../firmware/main/vertical.md) | Earlier EEPROM allocation, pressure trials and observer replay |
| [Derivative filter](../../firmware/main/dterm.md) · [rate control](../../firmware/main/rate_control.md) | Host studies of filtering, gaps, allocation and limits |
| [State machine](../../firmware/main/fsm-review.md) | Review of the earlier application; current [supervision](../../firmware/flight-core/safety.md) has its own checks |
