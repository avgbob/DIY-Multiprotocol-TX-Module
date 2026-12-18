# KF8XX protocol specification

KF8XX is a provisional name for the 2.4 GHz link of two-motor toy aircraft sold as KF800 / KF801 / KF804. Model compatibility is not established.

Everything here comes from receive-only captures in `avgbob/RC-Protocol-Lab` (handoff `e442fa7`, Grok's research up to `f8b09b2`), re-checked as described in `IMPLEMENTATION_REPORT.md`. Each statement carries one label:

| Label | Meaning |
|---|---|
| **MEASURED** | Read directly from captured frames or their timestamps. |
| **DERIVED** | A rule that reproduces every captured frame it applies to, byte for byte. |
| **INFERRED** | Fits the captures but was never observed directly. |
| **UNRESOLVED** | Open. The firmware value is a configurable guess or the behaviour is left out. |

Row-by-row sources are in `EVIDENCE_AND_ASSUMPTIONS.csv`.

## 1. Radio

| Item | Value | Label |
|---|---|---|
| Bit rate | 250 kbit/s, 2-level FSK/GFSK | MEASURED |
| On air | `AA`, `E6 E7 E7 E7 E7`, 30 coded bytes, most significant bit first. 36 bytes, 1152 µs | MEASURED |
| Trailer | None. No CRC after the 30 bytes | MEASURED |
| Deviation, modulation index, filter | Not measured | UNRESOLVED |
| Chip used by the stock devices | No teardown | UNRESOLVED |

This is the nRF24L01 frame format: one preamble byte (`AA` because the first address bit is 1), a 5-byte address, a 30-byte payload, with the chip's CRC and auto-acknowledge off.

## 2. Coding of a frame (DERIVED, 448 of 448 distinct captured frames)

A frame is 15 plaintext bytes `pt[0..14]`, coded into 30 bytes:

1. **Convolutional code.** Rate 1/2, constraint length 3, generators 111 and 101. Input bits are taken most significant bit first from `pt[0]`. The encoder starts at zero and has no tail bits. Each input bit `u` gives two output bits, `u ^ s1 ^ s2` then `u ^ s2`, where `s1` and `s2` are the two previous input bits.
2. **Interleaver.** Each group of 16 coded bits is a 4×4 matrix written by rows and read by columns. Each plaintext byte therefore maps to exactly one 16-bit group.
3. **Whitening.** XOR with the PN9 sequence x⁹+x⁵+1, seed `1FF`, taken a byte at a time from the low 8 bits of the register, **each byte bit-reversed**: `FF 87 B8 59 B7 A1 CC 24 …`.

Whitening is applied after coding and interleaving. A CC2500 with its hardware coding enabled whitens before coding, so this is not the CC2500 hardware chain even though the three building blocks are the ones TI documents.

## 3. Integrity checks (DERIVED)

| Check | Rule | Applies to |
|---|---|---|
| Outer | CRC-16/CCITT-FALSE (poly `1021`, init `FFFF`) over `E6 E7 E7 E7 E7` then `pt[0..12]`, stored high byte first in `pt[13..14]`. Same as init `130F` over `pt[0..12]` alone. | Every frame (448/448) |
| Inner | CRC-16/MODBUS (reflected poly `A001`, init `FFFF`) over `pt[5..11]`. High byte in `pt[1]`, low byte in `pt[12]`. | Transmitter frames (445/445) |
| Sum | `pt[6] = pt[1]+pt[2]+pt[3]+pt[4]+pt[5]` mod 256, `pt[7..12]` zero | Aircraft frames (3/3) |

## 4. Frames

`pt[0]` is `20` in every frame (MEASURED). Its meaning is UNRESOLVED.

| Frame | Layout `pt[0..14]` | Sent by | On | Label |
|---|---|---|---|---|
| Bind, unpaired | `20` `hi` `TXID×3` `table×4` `ED ED ED` `lo` `CRC×2` | Transmitter | ch 50 | MEASURED (TX1, TX3) |
| Bind, paired | `20` `hi` `TXID×3` `table×4` `RXID×3` `lo` `CRC×2` | Transmitter | ch 50 | MEASURED (TX1, TX2) |
| Aircraft | `20` `CA DE` `RXID×3` `sum` `00×6` `CRC×2` | Aircraft | ch 51 | MEASURED (3 aircraft) |
| Operational | `20` `hi` `OPID×3` `thr` `80` `80` `steer` `00 20 60` `lo` `CRC×2` | Transmitter | ch 52 | MEASURED (2 pairings) |

Operational fields:

| Byte | Content | Label |
|---|---|---|
| `pt[5]` | Throttle. `00`..`FF` captured (142 distinct values), rests at `00`..`03` | Range MEASURED, meaning INFERRED from operator stick markers |
| `pt[6]`, `pt[7]` | `80 80` in every operational frame | MEASURED. Meaning UNRESOLVED |
| `pt[8]` | Steering. `0B`..`F8` captured, `80` at rest, low values with the stick left | Range MEASURED, meaning INFERRED |
| `pt[9..11]` | `00 20 60` in 43,475 of 43,872 frames (99.1%). `00 20 A0` in 299 and `00 1F 60` in 98, in runs of seconds while the operator worked the controls | MEASURED. Cause UNRESOLVED (trim, rate or mode buttons are suspected, nothing was logged) |

How the aircraft turns `pt[5]` and `pt[8]` into two motor speeds was not measured.

## 5. Identities

| Item | Rule | Label |
|---|---|---|
| Transmitter ID | 3 bytes in bind frames | MEASURED on 3 transmitters. Whether it survives a transmitter power cycle is UNRESOLVED |
| Aircraft ID | 3 bytes in aircraft frames. Unchanged across aircraft restarts and with two different transmitters | MEASURED |
| Operational ID | `OPID[i] = (TXID[i] + RXID[i]) mod 256`, byte by byte, no carry between bytes | DERIVED on 2 pairings, one of them predicted before its capture. 24-bit addition and XOR do not fit. General validity INFERRED |

## 6. Channels

| Item | Value | Label |
|---|---|---|
| Transmitter bind frames | Channel 50 for all 3 transmitters | MEASURED |
| Aircraft frames | Channel 51 for all 3 aircraft | MEASURED |
| Advertised table, `pt[5..8]` of bind frames | `base, base+3, base+25, base+29`. Base 52 on TX1 and TX3, base 51 on TX2 | MEASURED |
| How the base is chosen | Three transmitters cannot settle it | UNRESOLVED |
| Operational channel | 52 (the base) for TX1 and TX3, continuously, with both copies of each frame | MEASURED |
| Use of the other three table entries | Frames seen on 55, 63, 77 and 81 are weak copies of the channel 52 frames gated at 102.4 ms, the Wi-Fi beacon interval. Channel 63 is not in the table. No hop was observed. Whether the link moves to another entry under interference is not known | UNRESOLVED |
| TX2 operational channel | TX2's base, 51, is the channel the aircraft use for their bind frames. TX2 has never been captured operating | UNRESOLVED |

The advertised table and the operational schedule are separate things in this specification and in the firmware.

## 7. Timing

All values are on the capture instrument's clock, which read about 0.05% away from another instrument.

| Item | Value | Label |
|---|---|---|
| Operational period | 5.00 ms. Median per capture segment 4999..5011 µs over 10 segments in the re-decode. 5002.6 µs on a second instrument | MEASURED |
| Second copy of an operational frame | Same 36 bytes again, start to start 329 bits = 1316 µs, on the same channel. Present in 10,534 of 10,704 captures long enough to show it (98.4%), always at 329 bits, on both transmitters captured operating | MEASURED |
| 5.42..5.46 ms intervals | Seen on frames captured without their second copy, mostly in weak or 64-byte captures. Probably a capture effect. Not established | UNRESOLVED |
| Bind frame period | 5340..5359 µs depending on the transmitter. Single copy | MEASURED |
| Unpaired/paired pattern | TX1 alternated the two frames in one session and sent paired only in another. TX2 sent paired only. TX3 sent unpaired every second slot | MEASURED. Rule UNRESOLVED |
| Aircraft frame spacing | 6383..6411 µs inside a burst | MEASURED |
| Aircraft cycle | 12 frames, then nothing until the next burst. Cycle 109.6..109.7 ms (110.2 ms on one aircraft). From the start of the last frame to the start of the next burst: 38.8 ms. RF silence: about 37.6 ms | MEASURED |
| What the aircraft does while silent | Listens on channel 50 for bind frames | INFERRED |

## 8. Link sequence

| Step | Observation | Label |
|---|---|---|
| 1 | An aircraft that is not linked sends aircraft frames on channel 51 on its own, before any transmitter is on | MEASURED |
| 2 | A transmitter that is not linked sends bind frames on channel 50 | MEASURED |
| 3 | The transmitter puts the aircraft ID in its bind frames after hearing the aircraft | INFERRED. A transmitter also advertised an ID while two aircraft were powered, so the field alone does not say which aircraft is there |
| 4 | Both kept sending for 4.9 s and 12.3 s in the two sessions captured. What ends this phase is not known | MEASURED duration. Trigger UNRESOLVED |
| 5 | The aircraft stops its frames. The transmitter stops its bind frames 0.14 s and 0.56 s later and operational frames appear on channel 52 | MEASURED twice, as seen by a receiver that only heard the aircraft weakly |
| 6 | Whether the aircraft keeps the pairing after a power cycle, and what either side does when the link is lost | UNRESOLVED |

## 9. Not known

No failsafe frame, telemetry, trim function, rate switch or auxiliary control has been identified. The firmware sends none.
