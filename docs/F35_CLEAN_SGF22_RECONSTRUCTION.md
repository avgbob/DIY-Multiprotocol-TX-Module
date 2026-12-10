# SAYZON F35 reconstruction from clean SGF22

This branch is the first genuine source reconstruction. It starts from clean upstream commit `1056d13dadc679ee78ec46277ea32851b49d64fb` and applies the F35 integration commit `f971e7b253c9bd34d2a3b58219bd59fb1295d2ba`, whose parent is the pinned upstream commit.

It is not based on the existing Review 2 or diagnostic F35 source.

## Source delta

The reconstruction changes only:

- `Multiprotocol/SGF22_nrf24l01.ino`: 309 additions and 4 deletions relative to the clean upstream file.
- SGF22 subtype registration in `Multiprotocol/Multiprotocol.h`.
- SGF22 menu registration in `Multiprotocol/Multi_Protos.ino`.
- Host regression vectors and build workflow.

The XN297 implementation is unchanged.

## Integration retained from native SGF22

- SGF22 protocol registration and callback entry point
- SGF22 RF initialization
- XN297 configuration and address helpers
- Existing packet/address buffers
- Existing framework identity source
- Existing channel conversion infrastructure
- Existing SGF22 hopping table and carry-corrected calculation
- Existing binding flags and scheduler callback contract
- Existing RF channel and TX/RX helpers

## F35-specific additions

| Addition | Justification |
|---|---|
| F35 subtype enum/menu entry | Makes F35 selectable as an SGF22 subtype |
| Bind channel 28 | Captured F35 bind channel |
| 8-byte A0/A1 packets | Captured F35 bind format |
| 9-byte flight payload | Captured F35 flight format |
| A0 acquisition phase | Receiver-driven F35 binding |
| A1 confirmation phase | Required after receiver participation |
| Four-frequency/two-transmission flight sequence | Captured F35 scheduler behavior |
| F35 application sequence/PID handling | Second packet is distinct and cannot use SGF22 resend |
| F35 flight address generation | Captured F35 RF address format |
| One-byte/empty response handling | Captured F35 receiver responses |
| F35 channel floor conversion | Preserves previously validated control packet behavior |

The exact polling intervals, timeout, RX window and per-slot power-down remain implementation control variables. They are not claimed to be stock-protocol requirements.

## RF operations

The reconstruction reuses native SGF22 RF setup and helpers. F35-specific RF operations are limited to:

- Bind-channel selection
- A0 TX
- RX entry for receiver participation
- Empty-response inspection
- A1 TX burst
- Flight-address write
- Four-channel retuning
- Flight TX
- One-byte response inspection

Each remains separately identifiable in `F35_callback()`. Scheduler simplification and standby experiments are intentionally excluded.

## Host and build result

Host identity/packet regression passed after adapting vectors to the clean reconstruction's receiver-driven startup and axis-floor behavior.

STM32 build passed:

- STM32 4-in-1
- AIR
- AETR
- `multi4in1:STM32F1:multistm32f103cb:debug_option=none`

Compiler report:

- Program storage: 117,660 bytes
- Dynamic memory: 4,664 bytes

These are Candidate-A reconstruction measurements, not evidence of hardware compatibility.

## Matched size comparison

Both builds use the same STM32 AETR configuration, Arduino CLI 0.32.2 and STM32 core 1.3.1.

| Build | Flash | RAM |
|---|---:|---:|
| Clean upstream SGF22 | 116,616 bytes | 4,648 bytes |
| Reconstructed F35 | 117,660 bytes | 4,664 bytes |
| F35 increment | +1,044 bytes | +16 bytes |

The reconstruction therefore adds 1,044 bytes of program storage and 16 bytes of global RAM to the clean SGF22 control under this configuration. This is a measured delta, not an estimate.

## Remaining work

- Produce an independent source-diff reduction report against the old standalone F35 implementation.
- Keep RX bounds fixes, battery telemetry and scheduler experiments separate.
- Hardware validation remains required before treating this reconstruction as a replacement.
