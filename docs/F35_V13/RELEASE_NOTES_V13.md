# SAYZON F-35 V13 Experimental: release notes (not published)

**Status:** experimental. Built and validated on the host only. Not flashed, not bench-tested, not flight-tested, not released.

| | |
|---|---|
| Branch | `sayzon-f35-v13-experimental` (avgbob/DIY-Multiprotocol-TX-Module) |
| Base | V11 `53c42b2f966a2da331934122c1468aa903e4e169` (`sayzon-f35-v11-upstream-candidate`) |
| Firmware change | commit `66279e9582ad87fd531f7e5addef4ba42dda07b9`, one file: `Multiprotocol/SGF22_nrf24l01.ino` (+16/−1), plus 2 lines in `Protocols_Details.md` |
| Research reference | RC-Protocol-Lab `research/f35-sgf22-final-findings-20261217` @ `6e6246648b1bbc3f422181c146590f65eefb585c`, `research/F35_SGF22_FINAL_20261217/` |

## What changes

The F35 hop row and the order of its four channels are now computed from the three identity bytes that are actually transmitted. These are `rx_tx_addr[1..3]`, which appear both in bind-packet bytes 5–7 and in flight-address bytes 1–3:

```c
uint8_t sum = rx_tx_addr[1] + rx_tx_addr[2] + rx_tx_addr[3];   // 8-bit wrap
row      = sum % 5;     // SGF22 hop-table row (existing table, unchanged)
selector = sum & 3;     // channel order within the row
order[4][4] = {{0,1,2,3},{0,3,1,2},{0,2,1,3},{0,3,2,1}};       // positions in the SGF22 table row
```

The indices are positions in the existing interleaved SGF22 table. In sorted-frequency terms the four orders are:

| Selector | Table positions | Sorted ranks | Example, row 4 |
|---|---|---|---|
| 0 | 0,1,2,3 | 1-3-2-4 (table order) | 24-55-39-71 |
| 1 | 0,3,1,2 | 1-4-3-2 (descending) | 24-71-55-39 |
| 2 | 0,2,1,3 | 1-2-3-4 (ascending) | 24-39-55-71 |
| 3 | 0,3,2,1 | 1-4-2-3 (table reversed) | 24-71-39-55 |

I checked these indices against the source table: every row of `SGF22_set_hops` is stored as sorted ranks 1, 3, 2, 4.

**Implementation:**
- A new `F35_set_hops()` is called once from `F35_initialize_identity()`. It runs on every `SGF22_init()`, which means every protocol start, RX-number change and bind.
- It reuses `SGF22_set_hops()` for the row, then reorders the four bytes of `hopping_frequency[]` in place.
- The flight callback is not changed. It still hops with `XN297_RFChannel(hopping_frequency[(packet_count >> 1) & 3])`, exactly as in V11, so nothing is added to the real-time path.
- I kept V11's `XN297_RFChannel` call rather than switching to `XN297_Hopping()`. On the nRF24 they are equivalent. On the CC2500 path `XN297_Hopping()` needs `XN297_HoppingCalib()`, which the F35 path does not run.
- In the compiled binaries, `SGF22_init()` is the only function whose code differs from V11 (all three channel orders). `SGF22_callback()`, the XN297 layer and every other protocol compile to identical instructions.

## What does not change

- Identity generation: the middle byte is still 00, so for every identity this module can generate, **the row is the same as in V11**. Only the order of the four channels can differ.
- Unchanged elsewhere:
  - bind and flight addresses, CRC, bind payload and bind state progression;
  - packet formats, sequence and PID progression;
  - packet timing (3,970 µs), TX polling and timeout, receive window;
  - telemetry (A1/A2), channel mapping, flight modes, AUX, neutral trims, control scaling;
  - reconnect behaviour and throttle-related protections.
- Other SGF22 sub-protocols (F22, F22S, J20, CX10, T28): unchanged. Their simulated packet streams are byte-identical to V11.
- No HOPDIAG, USB logging, diagnostic commands or scheduler changes.

## Effect by identity (generator identities, middle byte 00)

| V13 selector (`(id0+id2) & 3`) | V13 order | Same as V11? |
|---|---|---|
| 0 | table order | **identical to V11** |
| 1 | descending | different |
| 2 | ascending | different (same as V12's fixed order) |
| 3 | table reversed | different |

About one identity in four is unchanged. That includes the identity 2F 00 3D recorded on the bench as this module's own (row 3, selector 0). For that identity V13 transmits exactly what V11 does.

## Evidence status (keep these apart)

1. **Receiver row calculation:** strongly supported.
   - Direct row tests: 08 01 92 → row 0, 08 01 91 → row 4, 88 00 92 → row 1 (8-bit wrap), 08 02 F7 → row 1 (three-way discriminator).
   - 08 02 92 → row 1 is conditional.
   - On this module's identities, V13's row equals V11's, because the middle byte is 00.
2. **Receiver recovery-order algorithm (selector):**
   - Fitted post hoc on 10 identities.
   - Passed declared tests on 2F 00 3D, 08 00 93, 09 00 91 and 08 05 92.
   - 08 00 8F is partial, 08 00 91 unresolved, and the 08 01 91 selector check inconclusive.
   - This is the order in which the receiver *recovers* after losing the link. It is not a direct observation of a transmitter.
3. **Factory transmitter traversal:** directly captured on only two F35 identities: 08 00 92 (ascending) and 08 00 B1 (descending). V13 reproduces both. For every other identity, V13's order is the receiver-derived prediction.
4. **Expected improvement:** not demonstrated.
   - The bench showed that losing all but one channel causes a short dropout even with the stock order.
   - Matching the traversal is expected to align the transmitter with where the receiver looks during recovery. No reduction in dropouts and no improvement in flight has been measured.
   - Bench and flight comparisons against V11 are still required.

## Binaries

| File | Bytes | SHA-256 |
|---|---|---|
| `F35_V13_AETR.bin` | 117,764 | `3276faf48a9f87918a648f5951cc55c4db91ed282872b92d1c497f0f5565ab34` |
| `F35_V13_RETA.bin` | 117,764 | `eec32c93547929e6becf52911e45e93853ba5352826acbbbdc5e7e39596761cc` |
| `F35_V13_TAER.bin` | 117,780 | `c7e5c3fb1ca13729bfc681f17187e5a30b2b3dcceb80aa06764b36aaa9cd0325` |

**Build:**
- Platform: STM32 4-in-1, MULTI_AIR, serial; firmware version 1.3.4.77 (unchanged).
- Recipe: the same as the published V11 binaries. `tools/f35_v13_build/build_v13.sh` first rebuilds V11 and checks all three released V11 hashes byte for byte, then builds V13.
- Only AETR on the IRX4 Plus is the intended test target. RETA and TAER are build-verified only.
