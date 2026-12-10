# F35 minimal SGF22 reconstruction — Candidate A

## Provenance

- Pinned upstream reference: `1056d13dadc679ee78ec46277ea32851b49d64fb`
- Candidate-A starting commit: `55cdab97564e20fdadd972c4e1b366bcca24256a`
- F35 implementation ancestry begins at `f971e7b253c9bd34d2a3b58219bd59fb1295d2ba`
- Candidate A remains inside `SGF22_nrf24l01.ino`; it is not a separate protocol driver.
- The upstream XN297 implementation is unchanged by the Candidate-A F35 integration.

The candidate is a descendant of the pinned upstream revision. The ancestry is recorded separately because the pinned revision is not asserted to be the exact historical source of the original stock F35 implementation.

## Candidate-A scope

Candidate A preserves the currently validated F35 packet and bind behavior while using the native SGF22 registration, RF setup, buffers, identity infrastructure and hopping helper.

It does not introduce the Candidate-B scheduler experiment, an RX bounds fix, battery telemetry semantics or new XN297 behavior.

## Shared SGF22 calculation

F35 calls the existing `SGF22_set_hops()` helper and uses its existing five-row table. The table and overflow-corrected row calculation are not duplicated:

```
uint8_t val = uint8_t(high + low) % 5;
```

The F35 identity path supplies the zero-middle-byte identity fields to this helper. The existing table is retained unchanged.

## F35-specific behavior

| Behavior | Reason retained | Evidence/status |
|---|---|---|
| 8-byte A0/A1 bind packets | F35 packet format differs from native SGF22 | Stock captures |
| A0 acquisition and A1 confirmation | Receiver participates before control | Stock captures and hardware |
| 9-byte flight payload | F35 packet length | Stock captures |
| 3,970 us flight cadence | F35 scheduler timing | Stock captures |
| Two distinct packets per hop | New application sequence/PID behavior | Stock captures |
| F35 flight address | Address is part of F35 RF identity | Captures and validated vectors |
| F35 receiver response handling | Empty/one-byte responses observed | Captures |
| Seven logical states | Expresses bind, confirmation, TX and RX phases | Implementation structure; stock equivalence not fully proven |
| 125/25 us polling, 600 us timeout, 700 us RX window | Existing working timing control | Implementation decisions, not independently proven stock requirements |
| Per-slot RF shutdown | Existing behavior | Implementation decision; subject to Candidate-B study |

## Address generation

The flight address is `55 ID_HIGH 00 ID_LOW CRC8`. CRC-8 includes all four preceding bytes, including `0x55`, with polynomial `0x07`, initial value zero, MSB-first, no reflection and no final XOR.

Known vectors:

- `08 00 92 -> 14`
- `08 00 B1 -> FD`
- `0D 00 92 -> D4`
- `09 00 92 -> 7F`

The production identity path uses framework identity data and keeps the middle identity byte fixed at zero.

## RF-operation justification

| Operation | Candidate-A reason | Classification |
|---|---|---|
| SGF22 RF initialization | Shared XN297/NRF24L01 setup | Shared infrastructure |
| Bind-channel selection | F35 uses channel 28 | Capture-supported F35 value |
| Bind-address setup | Required for A0 acquisition | Capture/hardware-supported |
| A0 TX | Required bind packet | Verified |
| TX completion polling | Avoids entering RX before transmission completion | Required operational behavior; exact intervals provisional |
| RX entry after A0 | Required to observe receiver participation | Capture-supported |
| Empty enhanced response read | A0 acknowledgment is zero-length | Capture-supported |
| A1 TX sequence | Required after receiver participation | Capture/hardware-supported |
| Flight-address write | Required for control phase | Capture/hardware-supported |
| Per-hop retune | Required four-frequency operation | Capture-supported |
| Flight TX | Required control packet | Capture-supported |
| One-byte RX read | Observed F35 response | Capture-supported |
| RX/TX shutdown | Existing lifecycle behavior | Provisional; Candidate B may test alternatives |

## Candidate-A acceptance gate

Before Candidate B scheduler work:

- Host packet vectors must pass.
- Identity and hopping vectors must pass.
- Bind and flight state transitions must be deterministic.
- Native SGF22 subtypes must remain unchanged.
- AETR STM32 compilation must succeed.
- No production branch or known-working release may be modified.

Candidate A is not evidence that its polling or power-down decisions are stock behavior.
