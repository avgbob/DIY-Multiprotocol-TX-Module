# KF8XX bind failure: offline analysis of the 19 December captures

Offline only. No firmware was changed, nothing was flashed or transmitted. Source audited: `Multiprotocol/KF8XX_nrf24l01.ino` at `3021a39` (the source of reduced build B).

Labels: **MEASURED** read from the captures; **DERIVED** computed from them; **INFERRED** fits them but was not observed; **UNRESOLVED** open.

## Result in brief

1. **The module was almost silent.** In 176 s of capture while the MultiProtocol radio was the transmitter (80 s tuned to channel 50, 96 s tuned to channel 52) the dongle decoded exactly **one** frame from the module. A stock transmitter at the same strength produced 759 bind frames in 4.95 s on the same instrument. (MEASURED)
2. **That one frame is correct.** It is a paired bind frame, transmitter ID `3E2F44`, aircraft ID `FDB451`, table 52/55/77/81, and it equals the encoder's output for those values byte for byte, with no corrected bits. So the module had received the aircraft and learnt the right ID, and its on-air coding is right. (MEASURED, one frame)
3. **Most likely cause of the silence: the radio mode switch in my firmware.** On STM32 modules the nRF24L01 CE line is tied high (`NRF_CE_on` and `NRF_CE_off` are empty in `Pins.h`). `KF8XX_SetTxRxMode` relies on CE to move between receive and transmit and never powers the chip down in between. Upstream protocols that alternate (JIABAILE, Bayang) go through power-down first. The host simulation modelled CE as working, so it could not catch this. (Source: MEASURED. That it is the cause: INFERRED, not proven on hardware.)
4. **A second problem is waiting behind the first.** The stock transmitter's first two operational frames carry throttle `13`, then `00`. That fits the transmitter going operational when the throttle is touched, while the aircraft is still sending its own frames. My firmware waits for the aircraft to go quiet first. (INFERRED from one link-up. Not established.)
5. **The stock transmitter after link-up is not doing what the firmware does.** For the whole 9.4 s captured it sent single copies every 5.44 ms. The firmware sends two copies every 5.00 ms. (MEASURED for this transmitter in this session. Whether the aircraft cares: UNRESOLVED.)

## Phase 1 — files and timeline

| File as uploaded | SHA-256 | Lines | Raw records |
|---|---|---|---|
| `KF8XX_STOCK_CH52_INIT.log` | `a95a60a34e3f81dc2f34c8775c5026b000c13dbfc977e1ad46d6a38419eb8833` | 1,639 | 1,611 |
| `KF8XX_MPM_REDUCED_CH50_BIND.log` | `faca784fd7416465a5623191aaf3ed9b7e28e354c676ec2a41312d710e018744` | 2,797 | 2,779 |
| `kf8x_bindthrottle.log` | `3df8e2d9d99d982f608462539f3bf09d611fe76cdb7bddab4fa5ff82c430f6cb` | 4 | 0 |
| `kf8x_bindthrottle (1).log` | `59322b7fe17c1233ddbf994677c1645806e2a865000b0cb7d7de7f755aecca40` | 4 | 0 |

The two small files hold one console command each (`stop`, and `start`, which the dongle rejected). No RF data. Confirmed.

The file names do not describe the contents. The "STOCK_CH52" file is mostly the MultiProtocol radio, and the "MPM_CH50" file is mostly the stock transmitter.

Times are host UTC. Attribution comes from decoded transmitter IDs, not from the markers.

| Time | Tuned | Event | Who is on air (decoded) |
|---|---|---|---|
| 01:15:04–01:16:22 | 50 | `rxraw` with **no sync word set** after the preset | 0 records. Not evidence of silence: the receiver was not configured to trigger |
| 01:16:29 | 52 | `sync cfcfcfcf`, `rxraw 48 75` | |
| 01:16:30–01:18:06 | 52 | Operator marker afterwards: "before stock tx was multiprotocol radio" | Aircraft `FDB451` only, 183 frames, weak. **Nothing from the module** |
| 01:18:06.70 | 52 | Marker "stocktx" | |
| 01:18:07–01:18:12.6 | 52 | | Aircraft frames, last at 01:18:12.6 |
| 01:18:12.88 | 52 | | One stock paired bind frame (`1AFD28`), then operational frames `17B179` 5 ms later |
| 01:18:12.88–01:18:22 | 52 | | 1,265 stock operational frames. Capture stopped |
| 01:19:31 | 50 | `sync cfcfcfcf`, `rxraw 48 75` | |
| 01:19:32–01:20:01 | 50 | Before any marker | Aircraft frames. **One module frame at 01:19:46.85** |
| 01:20:01.52 | 50 | Marker "multiprotocl radio attempt bind" | |
| 01:20:01–01:20:52 | 50 | | Aircraft frames only, 512. **Nothing from the module for 50.5 s** |
| 01:20:52.51 | 50 | Marker "stock tx" | |
| 01:20:54.48–01:20:59.46 | 50 | | Stock paired bind frames, 759 in 4.95 s. Aircraft still sending |
| 01:21:05.41–01:21:07.58 | 50 | | Stock paired bind frames again, 326 in 2.08 s. Aircraft still sending |
| 01:21:17.37 | 50 | Marker "wontbind will reset aircraft" | |
| 01:21:18.6–01:21:23.9 | 50 | | No aircraft frames for 5.2 s: the power cycle |
| 01:21:26.01–01:21:29.12 | 50 | | Stock paired bind frames, 420 in 3.01 s. Last record of the capture |
| 01:21:46.18 | 50 | Marker "sucessful stock bind" | No records after 01:21:29: on channel 50 the link-up itself is not visible |

Unattributed: nothing decoded belongs to an unknown sender. Whether the module was still powered during the stock attempts is not recorded; no module frame appears there.

Charts: `timeline_ch50.png`, `timeline_ch52.png`, `stock_first_operational_throttle.png`.

## Phase 2 — decoding

Decoder: `kf8xx_tool.py`, self-test passed on the 464 reference frames before use. Every record was searched at every bit offset for the address, decoded with error correction and checked. Dataset: `packets.csv`, one row per raw record, including the rejected ones.

| Segment | Records | Valid | Rejected | Frames |
|---|---|---|---|---|
| Ch 52, module period | 263 | 183 | 80 | Aircraft `FDB451` 183 (1 with no corrected bits, up to 11 corrected) |
| Ch 52, after "stocktx" | 1,348 | 1,275 | 73 | Aircraft 9, stock bind 1, stock operational 1,265 (1,236 with no corrected bits) |
| Ch 50, before bind marker | 346 | 300 | 46 | Aircraft 299, module bind 1 |
| Ch 50, module bind attempt | 580 | 512 | 68 | Aircraft 512 |
| Ch 50, "stock tx" | 1,351 | 1,277 | 74 | Aircraft 192, stock bind 1,085 |
| Ch 50, after "wontbind" | 502 | 478 | 24 | Aircraft 58, stock bind 420 |
| **Total** | **4,390** | **4,025** | **365** | |

- **Rejections.** All 365 have the address pattern but fail the outer check. 336 are at −60 dBm or weaker, the level of the off-channel aircraft copies. The 29 stronger ones all fall in stock-transmitter periods. None is at the module's or the stock transmitter's level during the module periods. Nothing was repaired.
- **Checks.** Every valid transmitter frame passes the inner check. Every aircraft frame passes its sum.
- **Alignment.** All valid frames sit at the same bit position relative to the sync word, apart from 5 found one byte later and 1 found late in its record.
- **Signal level.** Aircraft copies −62 to −71 dBm on both tuned channels (the aircraft sends on 51; these are off-channel copies). Stock transmitter −47 to −54 dBm. The module's one frame −53 dBm.
- **Spacing.** Aircraft 6,367–6,386 µs. Stock bind 5,346–5,348 µs. Stock operational 5,440 µs.

## Phase 3 — is the module's on-air frame right?

| | Module frame (captured) | Stock frame, same aircraft (captured) |
|---|---|---|
| Plaintext | `20 7A 3E2F44 34374D51 FDB451 71 3B5B` | `20 7A 1AFD28 34374D51 FDB451 71 5161` |
| Transmitter ID | `3E2F44` | `1AFD28` |
| Table | 52 55 77 81 | 52 55 77 81 |
| Aircraft field | `FDB451` | `FDB451` |
| Inner check | `7A..71`, valid | `7A..71`, valid, same value because it does not cover the ID |
| Outer check | valid | valid |
| Corrected bits | 0 | 0 |
| Bit alignment | same | same |

- The captured coded block equals `kf8xx_tool.py bind 3E2F44 FDB451` exactly. The simulation result does extend to RF, on a sample of one frame.
- **The similar prefixes on channels 50 and 52 are the aircraft's frame**, not the module's. Every valid record in the channel 52 module period is the aircraft frame `20CADEFDB451AA…`, the same plaintext seen on channel 50, weak and heavily corrected. They are off-channel copies of the aircraft's channel 51 transmissions. There is no module operational frame anywhere in these captures, and no off-channel copy of a module bind frame either.
- **One oddity.** The module's frame is followed by a second frame start 329 bits later. The firmware sends bind frames singly. Two frames back to back is what an nRF24L01 does when two payloads are waiting in its transmit queue, which fits frames piling up unsent (see Phase 5). It also suggests the stock transmitter's 329-bit pair is produced the same way. (INFERRED)

## Phase 4 — state reconstruction

| Question | Answer | Label |
|---|---|---|
| Does the module send unpaired `ED ED ED` frames? | None captured | MEASURED (absence) |
| Does it send paired frames? | One, 15 s before the bind marker | MEASURED |
| Is the paired ID the aircraft's? | Yes, `FDB451` | MEASURED |
| Does it ever send operational frames? | None captured on channel 52 in 96 s | MEASURED (absence) |
| Were both transmitters on air together? | No module frame during any stock period | MEASURED (absence) |
| Failed against successful stock bind | Failed: two bursts of paired frames (4.95 s and 2.08 s), aircraft keeps sending throughout and after. Successful: 3.01 s of paired frames after the power cycle; the outcome itself is outside the capture | MEASURED |
| Does the power cycle show? | Yes, 5.2 s without aircraft frames | MEASURED |
| Throttle-dependent change | The stock transmitter's first two operational frames carry throttle `13`, then `00`, `02`, `04`. Later a ramp to `2F` and back. Tail `00 20 60` and bytes 6–7 `80 80` throughout | MEASURED |

Receiver states, all INFERRED:

- The aircraft was unlinked and sending for the whole module period. It never stopped, so it never reached a linked state with the module.
- The LED change shows it reacted to something. One correct paired frame carrying its ID was on air, and that may be what it reacted to.
- After the module attempt it ignored 7 s of correct paired frames from its own stock transmitter until it was power-cycled. One reading: it had latched the module's transmitter ID and was waiting for that transmitter. This would also mean a paired frame alone moves the aircraft into a waiting state in which it keeps sending. Not proven.

## Phase 5 — firmware audit

Replaying the observations against `3021a39`:

| Step | Expected from the source | Observed | Verdict |
|---|---|---|---|
| Receive aircraft frame on 51, bit-exact check | ID accepted during a bind request | The module's frame carries `FDB451` | Works |
| Store ID, build paired frame | Paired frame with correct checks | Captured, byte-exact | Works |
| Send a bind frame on 50 every 5,340 µs | About 187 frames per second | 1 frame in 80 s | **First divergence** |
| Hear the aircraft go quiet for 250 ms | Then go operational | Aircraft never went quiet | Not reached |
| Operational frames on 52 | Only after the above | None | Not reached |
| Throttle gate | Only applies to operational frames | Not reached | Not involved |

**Why the transmitter is silent (most likely).** `KF8XX_SetTxRxMode` does `NRF_CE_off`, writes CONFIG, `NRF_CE_on`. On this board both macros are empty: CE is permanently high. An nRF24L01 leaves receive mode through standby, which needs CE low, or through power-down. With CE high and no power-down, clearing the receive bit after the first listen window does not reliably put the chip into transmit. Payloads are then written into the queue and not sent. I also removed the transmit-queue flush while reducing flash size, so nothing clears them. Upstream code that alternates directions calls `XN297_SetTxRxMode(TXRX_OFF)` before each change (for example `JIABAILE_nrf24l01.ino` lines 266, 273–274, 365–377). Mine does not.

This also explains why receiving works (the chip gets into receive once and stays there) and why the one frame seen came as a back-to-back pair.

Ranking of the explanations asked for:

| Rank | Explanation | For | Against | Status |
|---|---|---|---|---|
| 1 | **RF sequencing: transmit not triggered after the first listen window** | 1 frame in 176 s at full strength; receive works; CE no-op in `Pins.h`; upstream power-down pattern absent; back-to-back pair | Mechanism not observed on the chip. One frame did get out, so the switch is not impossible, only unreliable | Most likely. Unproven |
| 2 | **Throttle-triggered transition not implemented** | Stock first operational frames at throttle `13`; aircraft still sending 0.28 s before; owner's observation; earlier sessions lasting 4.9 s and 12.3 s | One link-up. The first captured frame may not be the first sent. Order of "aircraft stops" and "operational starts" not resolved | Likely the next blocker. Not established |
| 3 | **Aircraft held in an intermediate state** | LED change; stock bind refused until power cycle | No frame shows the state directly | Plausible consequence, not a cause of the module's failure |
| 4 | **Operational timing differs from stock** | Stock: single copy, 5,440 µs for 9.4 s. Firmware: two copies, 5,003 µs | Earlier TX1 captures show two copies at 5.00 ms; which regime the aircraft needs at link-up is unknown | Open. Cannot matter until 1 and 2 are fixed |
| 5 | Quiet-period detection wrong | | The aircraft never went quiet, so the detector was never tested | Not exercised |
| 6 | Missing initialisation frames | | Stock operational frames from the first one are ordinary: tail `00 20 60`, nothing new in 9.4 s | Not supported |
| 7 | Incorrect on-air encoding | | The captured frame is byte-exact and the aircraft reacted | Contradicted (one frame) |
| 8 | Identity acquisition failure | | Paired frame carries `FDB451` | Contradicted |
| 9 | Incorrect paired identity | | Same | Contradicted |
| 10 | Simultaneous transmitters | | No module frame in any stock period | Not supported |

## What these captures cannot establish

- That the CE / power-down sequence is the actual chip-level cause. It needs a fix and a capture, or a logic analyzer on the module's SPI lines.
- Whether throttle input is what makes a stock transmitter go operational, and whether the aircraft stops its frames before or after the first operational frame.
- Whether the aircraft latched the module's ID. Only its refusal of the stock transmitter is observed.
- Whether the aircraft accepts a transmitter ID like `3E2F44` at all for operation.
- Whether single copies at 5.44 ms are required after link-up, or what makes a transmitter change to two copies at 5.00 ms.
- When the module's one frame was sent relative to what the operator did: it precedes the bind marker by 15 s.
- Anything about channel 50 between 01:15:04 and 01:16:22: the sync word was not set.

## Smallest next step

The existing evidence is enough to justify a firmware change before any new capture: restore the upstream pattern (power down between directions, flush the transmit queue before each frame) in a new build. That is a firmware modification and a flash, so it needs your go-ahead; this investigation did neither.

After that, one capture decides rank 1: dongle on channel 50, `sync cfcfcfcf`, `rxraw 48 75`, module in bind, aircraft off, 10 seconds. Expected: about 187 unpaired frames per second. If they are there, plug the aircraft in and watch them turn paired.

Rank 2 needs one stock capture that these runs did not contain: channel 51 through a stock link-up with a marker at the throttle touch, to see whether the aircraft stops before or after it.
