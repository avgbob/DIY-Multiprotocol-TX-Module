# Review 2 legacy XN297 hybrid — operator bench results, 2026-12-10

## Tested firmware
CI run 48570502090, workflow commit dbf6b473e88419912a3e0fd81c91a48592d87314, artifact 16416489781. F35_REVIEW2_LEGACY_XN297_AETR.bin; SHA-256 from CI log: 9e3faf3ab7a1e8c99ef9a573ba542833ad3706337e0914250aa36124e02f6ef5. Review 2 driver at 3538f18c9a0719b84e1b636ce8c249c7f86520ca with matched legacy XN297 files and CFLIE/MJXQ exclusions. See [diagnostic provenance](HARDWARE_DIAGNOSTICS_2026-12-10.md). Q X7, external iRangeX IRX4 Plus, STM32 AETR AIR, SGF22/F35, autobind off and EDF disconnected per bench checklist. Results are operator-reported.

## Results: 28/28 reported pass

| Group | Check | Result |
|---|---|---|
| Binding | Explicit bind RX 00 | Pass |
| Binding | Normal aileron response | Pass |
| Binding | Normal elevator response | Pass |
| Binding | Normal rudder response | Pass |
| Binding | Responsiveness matches BETAF35 | Pass |
| Endpoints | Aileron both hard stops and recovery | Pass |
| Endpoints | Elevator both hard stops and recovery | Pass |
| Endpoints | Rudder both hard stops and recovery | Pass |
| Endpoints | Throttle endpoints if measurable with EDF disconnected | Pass (operator did not specify measurement method) |
| Endpoints | No abnormal movement or loss of control | Pass |
| Modes | CH5 low | Pass |
| Modes | CH5 middle | Pass |
| Modes | CH5 high | Pass |
| Modes | CH6 behavior | Pass |
| Persistence | TX stays on, aircraft power cycle, recovery without Bind | Pass |
| Persistence | Aircraft stays on, TX restart, recovery without Bind | Pass |
| Persistence | Both power-cycled, recovery without Bind | Pass |
| Isolation | Change RX 00 to RX 01 without binding: no control | Pass |
| Isolation | Return RX 00 without binding: control returns | Pass |
| Isolation | Explicitly bind RX 01 and verify controls | Pass |
| Isolation | Return RX 00: no control | Pass |
| Isolation | Return RX 01: control returns without binding | Pass |
| Early termination | Initiate and cancel bind on paired RX 01 | Pass |
| Early termination | Binding mode ends | Pass |
| Early termination | Normal control returns | Pass |
| RF loss | Interrupt RF link with EDF disconnected | Pass |
| RF loss | Observe control surface behavior | Pass |
| RF loss | Restore link without rebinding | Pass |

Additional operator observation: "signal loss the plane enters into a neutral gyro position on the bench. rx # 63 bound as well, so whole set seems to work."

## Interpretation and limits
Persistent pairing and bind-on-request are supported by the three restart scenarios. Direct channel conversion passed physical endpoint checks on this hybrid; raw endpoint bytes were not independently captured, and throttle measurement method is unspecified. RX 00/01 isolation and RX 63 binding are demonstrated; not all 64 receiver numbers have been individually hardware tested. Neutral gyro position during signal loss is a bench observation, not proof of motor failsafe. No range or flight reliability claim. Results apply only to the hybrid with legacy XN297, not the sluggish current-XN297 Review 2 build.

Outstanding: isolate XN297 responsiveness regression, determine cause of protocol discovery/headroom issue, correlate low-battery telemetry with measured voltage and stock TX warnings, finalize constrained target configuration and release matrix, retest any final upstream-compatible implementation. No upstream PR or comment posted.
