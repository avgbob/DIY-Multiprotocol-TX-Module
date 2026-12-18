# KF8XX implementation report

Date: 2026-12-18. Branch `experimental/kf8xx` of `avgbob/DIY-Multiprotocol-TX-Module`, based on upstream master `a4c78ca`.

**The firmware is experimental and untested on hardware. Nothing was flashed and nothing was transmitted.** KF8XX is a provisional protocol name and 125 a provisional protocol number.

## What has been validated, by level

| Level | Status |
|---|---|
| Compilation | Done. Three STM32F103CB binaries with the pinned toolchain, reproducible by hash. |
| Host simulation | Done. 16 tests, 5,415,636 checks per channel order, 0 failed. |
| Byte-level validation | Done. All 16 reference vectors and all 448 distinct captured frames, through the firmware encoder and through the simulated radio driver. |
| Hardware acceptance | **Not done.** No module flashed, no frame sent, no aircraft linked. |
| Flight validation | **Not done and not planned here.** |

## Phase 1 — independent verification

| Step | Result |
|---|---|
| Handoff `e442fa7` read, with Grok's research up to `f8b09b2` | Done |
| The 20 handoff tests | 20 of 20 pass as shipped, inside the repository checkout |
| Grok's addendum tests (`test_codex_addendum_and_audit.py`, `test_implementation_vectors.py`) | 10 of 10 pass |
| 16 reference vectors | 16 of 16 byte exact: firmware encoder, a separate reference codec, and a third implementation in Python |
| 448 distinct frames | Re-decoded from the raw capture logs with a decoder that shares no code with the handoff or with Grok. Same 448 plaintexts, same 448 captured blocks |
| Upstream audit | No upstream protocol uses a convolutional code, an interleaver, PN9 whitening or the address `E6 E7 E7 E7 E7`. KF606, the closest by name, is unrelated. Grok's survey of MultiProtocol and DeviationTX reaches the same result |

### Findings against the handoff (`e442fa7`)

| # | Handoff | Found | Effect |
|---|---|---|---|
| H1 | "Three implementations agree on every frame (`test_c5`)" | `test_c5` compares two. The Grok decoder is used to build the evidence file, not in that test | None on the result: my decoder is a further independent one |
| H2 | Throttle `00`..`FD`, steering about `0F`..`F3` | The frames hold throttle up to `FF` (306 frames) and steering `0B`..`F8` | Throttle mapped to the full byte |
| H3 | 45,802 transmitter and 15,111 aircraft frames | The evidence builder stops at 3,000 raw lines per segment. Without the cap: 51,916 and 15,111 (67,027 in total), 99.03% and 96.14% needing no correction. The set of distinct frames does not change | Counts only |
| H4 | Second-copy spacing "INFERRED, not re-derived" | Measured: 329 bits, 1316 µs, in 10,534 of 10,704 captures long enough to show it | Default set to 1316 µs |
| H5 | Aircraft active 77.2 ms + silent 38.8 ms | Sum exceeds the 109.7 ms cycle by one frame slot. Grok's correction is right: 12 frames, about 37.6 ms of RF silence | Simulated aircraft and the lower bound of `KF8XX_LINK_QUIET` use the corrected figures |
| H6 | Hardware section calls the coding "exactly TI's hardware scheme" | The link whitens after coding; the CC2500 hardware whitens before | CC2500 hardware coding is of no use |

### Findings against Grok's research

| # | Grok | Found | Effect |
|---|---|---|---|
| G1 | Second copy at 328 bits (1312 µs) for TX1, 329 for TX3 | 329 bits for both. TX1: 10,507 second copies, none at 328. The 40-byte captures start one bit before the coded block, which accounts for one bit | One value for both |
| G2 | Addendum section 6, table of reference vectors | Five of its eight coded blocks do not match the captured blocks (43 to 102 bits differ). `TX1_OP_NEUTRAL` `20F685C53D04808080002060702B2B` fails the outer check and is in no capture. The JSON vector files are correct | **Do not take vectors from that table.** Use `vectors/` |
| G3 | Earlier audit: second copy 36 bytes (1152 µs) after the first | Superseded by Grok's own later work and by G1 | None |
| G4 | "Operational link sits continuously on the first table entry" | Agrees with what I re-decoded on channel 52. I did not re-analyse the leakage argument for the other channels | Default schedule; the rest stays configurable |
| G5 | Tail bytes "likely trim" and "likely mode switch" | Plausible, unproven | Not implemented |

## Phase 2 — firmware

One new file, `Multiprotocol/KF8XX_nrf24l01.ino`, and registration lines in the shared tables.

| Part | Function | Notes |
|---|---|---|
| Coding | `KF8XX_encode`, `KF8XX_interleave`, `KF8XX_whitening` | One plaintext byte gives one 16-bit group, so the encoder works byte by byte with no bit buffer |
| Checks | `KF8XX_inner_crc`, `KF8XX_outer_crc`, `KF8XX_finish_packet` | Outer CRC through the existing `crc16_update` |
| Identity | `KF8XX_initialize_txid`, `KF8XX_operational_id` | Transmitter ID from the module ID and RX number. Aircraft ID learnt over the air and stored per RX number. No captured ID in the source |
| Advertised table | `hopping_frequency[0..3]` | Base, +3, +25, +29 |
| Operational schedule | `kf8xx_sched_first`, `kf8xx_sched_len`, set from the option value | Separate from the table. Default: first entry only |
| Control mapping | `KF8XX_controls` | CH1 steering, CH3 throttle (AETR). Everything else constant |
| Radio | `KF8XX_RF_init`, `KF8XX_SetTxRxMode`, `KF8XX_send` | Upstream nRF24L01 driver, chip CRC off |
| Link | `KF8XX_parse_rx_packet`, `KF8XX_rx_frame`, `KF8XX_callback` | See below |

Link behaviour, all of it INFERRED from the captures and none of it accepted by an aircraft yet:

1. Every start sends bind frames on channel 50 and listens on channel 51 between them.
2. With a bind request, the first aircraft frame that checks bit for bit gives the aircraft ID, stored in EEPROM. Without one, only the stored ID is recognised.
3. Paired bind frames continue while the aircraft is heard. When it has been silent for about 250 ms the module goes operational.
4. No operational frame is ever sent before the bound aircraft has been heard.

Options in the source, each tagged with its evidence class: bind and operational channels, base channel, periods, copy spacing, quiet time, bind frame alternation, throttle gate. Option value on the radio: 0 first table entry (measured), 1 to 3 another entry, 4 rotation over the table (all three untested).

Not implemented, on purpose: trim, rate or mode bits, auxiliary channels, failsafe, telemetry, hopping by default, re-link after loss, CC2500 transport.

Two safety choices that are not protocol facts: throttle stays at zero after link-up until the stick has been low, and the link phase runs at bind power.

## Phase 3 — verification

See `BUILD_VALIDATION.md` for numbers and `results/` for the logs.

| Requested | Test | Result |
|---|---|---|
| Byte-exact comparison with every vector | T03, T04, T05 | 16 vectors, 448 frames. 403 transmitter frames rebuilt from IDs and stick values alone. 42 are not reachable by design (37 with another tail, 5 with steering beyond `F5`) and are covered by the encoder check |
| Exhaustive throttle and steering | T06 | 2,048 × 2,048 channel values, 60,160 distinct frames, each checked against the reference codec |
| Identity arithmetic with overflow | T07 | 3 × 65,536 byte pairs, no carry between bytes |
| Bind state machine | T09 to T13 | Learn, store, link, stored-ID link, no-ID case, another aircraft ignored, 300 random phases and acceptance delays, corrupted frames rejected |
| Scheduler and timing | T15 | 12 option values, 4,000 periods each, no drift |
| Initialisation, reset, failsafe | T16 | Restart returns to the link phase. No failsafe frame exists |
| Radio configuration | T08 | 250 kbit/s, 5-byte address, no CRC, 30 bytes |
| EEPROM | T14 | 64 slots, inside 1783..1974 |
| Regression against other protocols | Build comparison, upstream CI | Disabled build identical to upstream. Enabled build changes one table. KF8XX does not fit the T18 / T-Lite 5-in-1 air builds and is excluded there, which keeps them identical to upstream |
| Flash and RAM | Build | +1,420 bytes, +8 bytes. 68 bytes left |
| Compiler output, scheduler load | Symbol table, disassembly | Estimate only, not measured on a target |
| AETR, RETA, TAER binaries | `binaries/` | Built, marked UNTESTED |

The non-default build options (`KF8XX_BIND_ALTERNATE`, `KF8XX_DUP_SPACING` 0) compile and run in the harness, but the tests assert the default behaviour only, so those variants are unverified.

Limits of the simulation: SPI transfer time is not modelled, so the real spacing of the two copies is unknown (OPEN_QUESTIONS Q10). The simulated aircraft is the inferred model.

## Phase 4 — files

| File | Content |
|---|---|
| `PROTOCOL_SPECIFICATION.md` | The protocol with a label on every statement |
| `EVIDENCE_AND_ASSUMPTIONS.csv` | 56 rows: 22 measured, 7 derived, 8 inferred, 14 unresolved, 5 design choices |
| `OPEN_QUESTIONS.md` | 20 questions with the capture or bench step that closes each |
| `BUILD_VALIDATION.md` | Toolchain, hashes, sizes, regression, test results |
| `BENCH_TEST_PLAN.md` | Stock comparison with propellers removed, authorization gates |
| `HARDWARE_COMPATIBILITY.md` | nRF24L01 against CC2500, modules |
| `SHA256SUMS.txt` | Every file of this directory and the firmware files |
| `tests/`, `build/`, `vectors/`, `results/`, `binaries/` | Harness, scripts, vectors, logs, UNTESTED binaries |
| `diagnostics/` | Reduced AETR build, padded control builds and the plan for the protocol-enumeration problem seen with near-full images. Cause not established |

## Privacy audit

| Check | Result |
|---|---|
| Commit author and committer | `avgbob <avgbob@users.noreply.github.com>` |
| Real name, personal e-mail, Windows user name, local folder paths in the added files | None |
| Device identities | The transmitter and aircraft IDs of the captured toys appear in `vectors/` and in test data, as they already do in the public RC-Protocol-Lab handoff. They are not in the firmware |
| Binaries | Built in a neutral path. No build path or user name string found in them |

## Repository state

New branch only. No release, no tag, no pull request. Upstream master, the fork's master, SGF22, F35, V11, V13, PR #1231 and PR #1235 are untouched.
