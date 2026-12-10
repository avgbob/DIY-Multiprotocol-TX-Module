# F35 XN297 responsiveness isolation matrix

This branch is a diagnostic-only fork from the reviewed F35 source. It does not
modify the responsive baseline or the production candidate, and it does not
include the separate battery-telemetry work.

## Build provenance

- Branch: `sayzon-f35-diagnostic-isolation`
- Source base: `3538f18c9a0719b84e1b636ce8c249c7f86520ca`
- Legacy XN297 source: `cac628697a4935f563d587900c8ae41d4c31b6e6`
- Toolchain: Arduino CLI 0.32.2, STM32 core 1.3.1
- Board: `multi4in1:STM32F1:multistm32f103cb:debug_option=none`
- Configuration: `MULTI_AIR`, STM32, AETR, no PPM/CFLIE/MJXQ
- Cadence and protocol source are unchanged: F35 3,970 us slot timing,
  original hopping, binding, packet format and channel mapping.

## Variants

| Build | XN297 path | Additional instrumentation | Purpose |
|---|---|---|---|
| control-current | current TX + current RX | none | Review 2 control |
| control-legacy | legacy TX + legacy RX | none | responsive legacy control |
| D1 | current TX + current RX | callback gap, encode time, input age | current dynamic timing |
| D2 | legacy TX + legacy RX | same timing counters | legacy dynamic timing |
| D3 | legacy TX + current RX | none | TX-only isolation |
| D4 | current TX + legacy RX | none | RX-only isolation |
| D5 | current TX + bounded current RX | decoder rejects PCF length above caller buffer | malformed-input safety |
| D6 | current TX + current RX | suppresses F35 telemetry reporting only | UART/telemetry contention control |

Mixed builds preserve the selected legacy helper and table set; the other half
remains byte-for-byte from the current source. The host test exercises both
packet encoders across multiple PIDs and payload lengths before compilation.

## Host coverage

The regression test compares current and legacy enhanced encoding for payload
lengths 1 and 9 and PIDs 0–3. Decoder boundary tests cover zero-length, one-byte,
valid multi-byte, truncated/over-reported PCF lengths, PCF 32 and PCF 33. A
16-byte canary is checked after every bounded decode case. This is a bounded
memory test, not evidence of receiver acceptance.

The decoder guard in D5 is deliberately isolated. It rejects `pcf_size > len`
before the decode loop; the existing `pcf_size > 32` check remains. D1/D2
instrumentation uses `micros()`/`millis()` and emits one summary line per 32
callbacks, so its absolute timing must not be compared with an uninstrumented
build. It is intended to reveal relative callback gaps, encoder duration and
input age.

## Bench procedure (EDF disconnected)

1. Keep the model, identity, channel order (AETR), module and receiver setup
   fixed. Start with `control-current`, then verify `control-legacy`.
2. For each build, bind only when required by the existing test setup. Observe
   bind completion, control latency, reconnect after receiver power cycling and
   behavior after transmitter telemetry is enabled/disabled. Do not connect the
   EDF or arm a motor.
3. Compare D3 and D4 to `control-current` under the same conditions. A change
   only in D3 implicates the enhanced TX path; a change only in D4 implicates
   enhanced RX handling or malformed receiver responses.
4. Compare D1 with D2. Record `F35D age=... enc=... cb=... gap=...` lines and
   whether telemetry on/off changes the counters or the observed lag.
5. Compare D6 with `control-current`. D6 leaves RF receive/decode active but
   suppresses F35 telemetry reporting, so improvement here supports a UART or
   reporting-contention mechanism without proving it is the sole cause.
6. D5 is the memory-safety diagnostic. Its malformed PCF vectors are exercised
   on the host; on the bench, use it only as a responsiveness comparison and
   retain the current control as the acceptance reference.

## Interpretation

| Observation | Interpretation |
|---|---|
| D3 improves, D4 does not | TX implementation/timing is implicated |
| D4 improves, D3 does not | RX decoder or malformed-response path is implicated |
| D6 improves while D3/D4 do not | telemetry/UART scheduling is implicated |
| D1 age/gap rises with lag and D2 does not | callback/input freshness or execution timing is implicated |
| D5 differs only on malformed traffic | decoder bounds handling is implicated |
| controls do not reproduce their known relationship | build/configuration or bench conditions are invalid |

These outcomes establish isolation, not a general hardware-causality claim.
The binaries' `BUILD_INFO`, source provenance, ELF, disassembly, symbols,
sections and SHA256SUMS are included in each Actions artifact.

