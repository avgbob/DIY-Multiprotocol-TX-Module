# Evidence-ranked change manifest and decision

**Retain 14 A1 slots.** Ten is a plausible R2 minimum under a continuous transmission model. It is not a measured total. Removing four attempts risks incompatibility with a receiver counting confirmations or tolerating losses. Four extra intervals cost 63,668 µs, which can itself be harmful if an early short acquisition window closes. No evidence establishes a probability distribution over those receivers. This is a conservative interoperability decision, not a claim that 14 maximizes a measured probability or matches stock. No failed or successful MultiProtocol P51 attempt was in the supplied kit.

Ranks used below are **A** for capture bytes or inspected code, **B** for fitted behavior and conditional deductions, and **C** for design choices or receiver assumptions. All times are µs unless stated otherwise. The experiment is built only from a temporary tree. See [reproduction and boundaries](README.md), [per-slot comparison](handoff.csv), [extended simulation](timeline.csv), [calculations](comparison.txt) and [complete count sets](counts.txt).

## Stock versus both baselines

SH denotes the exact STOCK_HANDSHAKE diagnostic binary. Only behaviors supported by the kit, compiled path or common source are attributed to it. Unavailable diagnostic source prevents a complete source-level diff. The table covers the candidate's intentional changes from V13 and known differences from SH.

| Behavior and evidence | V13 | SH | P51 candidate |
|---|---|---|---|
| Radio and startup **A**. Captures decode as 1 Mbps enhanced scrambled, five-byte address, CRC16, NO_ACK=0. Actual stock registers and power-up sequence unknown. | SGF22 RF setup on nRF emulation, channel 28, c7953cbba5, zero-byte bind RX | Same base, diagnostic instrumentation. Exact initialization unverified | Reuse V13 radio setup, add P51 bind-channel entry. Separate dispatch and state. Explicit bind acquires, ordinary no-bind start enters control directly. |
| Identity **A/B**. Both runs carry 08 00 14, address 55 08 00 14 8f. | Generated 55, ID bits 15–8, 00, ID bits 7–0, CRC8 polynomial 07 init 0 | Generated per README. STOCK_ID is a different image | Same generator. 0814 is the offline vector only. Acceptance of another identity is unknown. |
| A0 **A**. a0090b8100080014, adjacent medians 15,915 and 15,919 | 15,910 | 15,910 | 15,917, midpoint compromise **B**. Repeat until valid empty reply. |
| A0 RX **A**. R2 empty at +480 start-to-start. No TX-side stock trace. | TX-done polls 125 through 600 by 25, then RX for 700. Zero-length CRC-valid frame triggers transition. | Same nominal polling and listen constants | Same deadlines. Dedicated bounded reader rejects length greater than configured width before decoding. No PID echo test. Empty replies during tail do not restart it. |
| Post-ACK A0 and A1 phase **A**. R2 two more A0s then A1 at +47,752 | No tail. After listen returns 100, first A1 at +925 to +1,400 on success | Two A0s plus remainder of last slot. First A1 at +47,730 | Two A0s then +47,751 irrespective of successful poll index. |
| A1 **A/C**. a100000000080014, nine visible R2 packets over ten positions | 14 transmissions, no listen. Immediately switches address after queuing last A1 | 14, no A1 receive state | 14. Wait for TX complete, listen 700 after every A1 with six-byte RX width. Record matching 50/51 in volatile flags, never gate or shorten. Switch address after final listen. |
| Timeout and cancellation **A/C** | A0 timeout retries. End_Bind can start flight before ACK or shorten A1 | Tail and timeout behavior outside normal compiled path not fully established | Bind TX timeout including A1 returns to acquisition. Operator cancellation stops candidate until reinit. No automatic claim of link. Normal control timeout consumes its slot. |
| First control **C** from ACK-eliciting A0 | +223,665 to +224,140 | +270,470 | +270,589. The C10 alternative would start +206,921. |
| PID **A/B** | XN297 enhanced writer increments modulo four, persists across mode changes | Common base, internal diagnostic handling unverified | Same writer, no forced PID reset. Relative to A0 PID 2, candidate PID 3 on first control, SH projected 3, V13 projected 1. C10 also gives 3. |
| Hopping **A/B** | Wrapped identity sum selects row modulo 5 and permutation modulo 4, two packets per channel | Generated plan per README | Same. 0x1c gives row 3/order 0, 21→52→36→68. Start at position zero **C**. |
| Operational timing **B** | 3,970 each, 31,760 per cycle | Same compiled control period | 3,973 then 3,987, mean 3,980, cycle 31,840. Existing V13 status handling and 520/95/600 TX polling with 700 RX retained. |
| Control bytes **A/C** | 120-slot sequence, axes throttle/rudder/elevator/aileron, CH5 10/14/18, CH6 20 and high-bit latch, neutral 10 42 suffix | No documented payload changes, not independently verified for every path | Reuse builder, map throttle code 00 to 01 for P51 only. Neither run contains 00 among 66,240 in-plan controls. **01 is not verified motor-off.** Other codes preserved. No invented trim/action mappings. |
| Instrumentation | Production telemetry | USB diagnostic events and image-specific logging | No diagnostic USB protocol. Confirmation flags are internal. Stage only subtype 6 in the isolated build, leave 0–5 untouched. |

V13 references in Multiprotocol/SGF22_nrf24l01.ino are lines 34–48, 96–160, 201–225, 365–418 and 420–510. See XN297_EMU.ino lines 116–163, 306–355 and 422–454 for address, enhanced PID and receive handling. Scheduler deadlines in Multiprotocol.ino lines 740–824 do not include late callbacks, settle time, forced updates or USB costs. A captured +480 is relative to the transmitted preamble. Neither +480 nor a 700 listen duration proves the reply falls in an actual powered RX interval. This remains a failure path shared by the candidates.

## Compiled SH audit

All eight standalone files were compared byte-for-byte to the supplied kit. [kit.txt](kit.txt) pins hashes and instruction checks. SH image SHA-256 is ea2547ea0f10b2e1b592fc462b6cb9f80f353adb0a2e0f5ae51d98d7e915efd9. These are hexadecimal **file offsets** from Thumb disassembly, not mapped flash addresses.

* 3170 sends A0. 31ee schedules 700. With no tail active, 3240 branches to 3282. On accepted ACK, 3294/329e stores two and 32aa/32ae returns to slot completion.
* 3250/3256 decrements and tests the tail. Nonzero goes through 327c–3280 for another A0. Zero sets state 3 and count 14 at 3258–3260. Both paths reach 3266–3270. When elapsed ≤15,909, 32b0 and 32b4 compute 15,872 minus elapsed plus 38. Thus the final A0 gets a **full grid interval**. The overrun fallback at 3272 is 25. GENERATED instead returns 100 at 323c.
* 32ca/32cc sends A1, 32e4–32ec decrements and loops via 3150, returning 15,910. 32f0 exits via 3146 and 3150. No A1 listen is scheduled on this path. Control remainder at 34b8–34c8 computes 3,968 minus elapsed plus two. SH therefore already fixes the tail and phase. It does not replicate every observed operational detail. No assumption about measured timing of the instrumented binary is needed.

## Reconstruction and count limits

Use the R2 A048 ACK-eliciting A0 as time zero. A0s at 15,922 and 31,874 precede A1 at 47,752. The last A0→first A1 interval is 15,878. R2 records A1 positions 1–6 and 8–10. At position 7 only the 51 00 00 08 00 14 reply is observed at 143,752. Its preceding A1 is 16,396 earlier, so subtracting a nominal 15,913 gives 483, not a directly recorded same-slot interval. 1,170 USB bytes were lost. A missing 50 is inconclusive. The F35 P051 A051 observations of 50 then 51 do not establish a mandatory P51 exchange or fixed count.

The last visible A1 is at 191,062. Exact stock transmission after that point is unknown. The first recorded operational packets occur **47,189,373** (R1) and **81,080,614** (R2) after their last visible bind transmission. Intermediate RSSI scans do not recover packet bytes. [handoff.csv](handoff.csv) projects the rest of A1 and four complete operational cycles, keeping stock fields blank when absent. No reconstruction can turn those blanks into measurements.

**Count enumeration.** R1 records two A1s beginning four slots after the preceding A0, allowing 0–3 earlier unobserved A1s. R2 has no prefix gap and ten elapsed A1 positions. Nine actual transmissions remain possible if the unseen position was silent. The count analysis explicitly assumes one send per slot, no restart, the next bind-grid boundary for the first control, and continuous device time. Without these assumptions the captures bound observed packet counts but cannot identify a total.

For each run let m be remaining A1 slots including the first recorded one, u the missing prefix, j the number of control intervals to the first visible control, and D its elapsed time since the first visible A1. For every integer m from the minimum to floor(D/Bmin), test whether any nonnegative integer j satisfies

    m Bmin + j Fmin ≤ D ≤ m Bmax + j Fmax

Add u to each feasible m. Free phase permits any j. Fixed phase requires j modulo 120 = 96 or 88 respectively. Continuous PID also requires (m+j) modulo 4 = 3 or 2. The 120-slot period is divisible by four. These are interval-feasibility calculations using mean periods, not estimated count probabilities. Capture jitter and asymmetric slot durations are not fitted per packet over the missing segment.

[Every feasible count](counts.txt) is given as inclusive ranges and singletons without a hand-picked upper count. Wide-free uses 15,000–16,800 and 3,800–4,150 as deliberately broad bounds. Sensitivity uses 15,900–15,940 and 3,976–3,985. Tight narrows the latter to 3,979–3,982. Long runs permitted by missing time are mathematical possibilities, not evidence for thousands of A1s.

* Free phase permits every common count 10–3,150 in the wide case, 10–2,971 in sensitivity.
* With fixed phase and continuous PID, sensitivity permits R2 counts 10, 14, 34, 38, 42 and many more. R1 allows 3–6, 31–34 and more. The first common count is 34. Tightening the period moves the first common solution to 1,926. That instability undermines exact extrapolation. It does not justify such a long burst.
* R2 at 10 and 14 requires average flight periods around 3,980.005 and 3,976.878 respectively. R1 and R2 need not have maintained the same starting phase, uninterrupted transmitter state or constant clock ratio through the gap. No count is independently confirmed.

## Control acquisition after an otherwise successful bind

**Order and payload.** With channel 21 as a relative anchor and a nominal 3,980 µs wrap estimate, the first and A056 observations on 21 set the fitted clock. Score all six permutations of the other channels in the opening sweep. The best scores for 21,52,36,68 are 877/1,048 and 898/1,010 versus 712 and 670 next best. The first observations on 21 are b0 01 80 80 81 18 00 10 42 (PID 0) and ac 01 80 80 80 18 00 10 42 (PID 3). Those correspond to relative positions 96 and 88 if the V13 cycle origin is adopted. They do not identify the first hop. The projected startup vector 80 01 80 80 80 18 00 10 42 occurs later on channel 21 once in R1 and 68 times in R2. It assumes centered axes, minimum throttle, CH5 high and CH6 inactive. Live sticks are not overridden.

The observed low seven bits of byte 0 cover 00/01, 04/05 through 38/39. The candidate repeats every 120 slots. After re-indexing at the first visible control, the sequence, channel and relative PID agree for all 11 recorded packets in the opening three cycles. Payloads differ by one aileron code on some packets. Among in-plan frames, PID minus predicted index is constant on 36,396/42,944 R1 and 23,214/23,296 R2 frames. The remaining offsets differ by two. Recorded off-plan channels 20 and 53 are excluded and counted separately. R1 action and trim suffixes beyond V13 neutral controls are not implemented. Neither perfect recorder labeling nor uninterrupted PID across bind and flight is established.

**Competing receivers.** The following are falsifiable examples, not receiver specifications. C10 and C14 use identical revised timing except for burst length. A qualifying reply alone is not evidence of acquisition on other channels. Values below assume the receiver already accepted the identity, correct hop rotation and a fixed grid. V13 uses nominal TX completion at 500. See sensitivity.py for all four rotations and wider timing windows.

| Receiver starts after | V13 | SH | C10 | C14 |
|---|---:|---:|---:|---:|
| 10 A1s, matched opportunities in 32 slots, ±250 µs | 0 | 12 | 32 | 16 |
| 14 A1s, same criterion | 0 | 14 | 16 | 32 |
| 10 A1s, wait on ch21 until next matching TX, µs | 17,119 | 63,549 | 0 | 63,668 |
| 14 A1s, same wait | 16,971 | 3,851 | 12 | 0 |

A receiver waiting only 32 ms after ten slots misses C14. One waiting 80 ms can see either. A strict first-sequence check can reject a transmitter already sending controls despite a channel coincidence. Conversely, a receiver requiring 11–14 aligned A1s can never accept C10. With independent 90% packet reception and ten successes required, the illustrative binomial probabilities are 0.349 for ten attempts and 0.991 for fourteen. These inputs are assumptions, not observed loss rates. For a receiver that keeps listening until the burst ends, the extra four attempts have no opportunity penalty beyond latency. With wrong rotation, all four transmitters can miss the entire modeled window. A bind followed by control acquisition failure therefore remains possible. The model cannot diagnose a particular aircraft.

## Drift and resynchronization

The first channel-21 sweep fits 3,979.3525 and 3,981.0979 µs per slot. Same-channel adjacent medians are 3,972 and 3,974. A constant recorder scale cancels in the flight-to-bind ratio. The observed ratio exceeds 3,970/15,910 by 2,041 and 2,229 ppm. Equivalent flight periods normalized to V13's bind period are 3,978.10 and 3,978.85. Clock gain alone cannot reconcile both periods simultaneously. Changes of clock scale, recording delay or different internal clocks remain possible. The revised 3,973/3,987 split fits the adjacent medians and the average. The second interval is inferred, not directly timed across a retune.

Signed unwrapped timing error in recorder µs after starting aligned, calculated as cycles × (TX cycle × observed bind median / TX bind period − 8 × fitted slot). This compares period ratios, not calibrated RF clocks. Negative means early.

| TX and stock session | 1 cycle | 10 | 100 | 1,000 |
|---|---:|---:|---:|---:|
| V13 or SH, R1 | −64.8 | −648.4 | −6,483.9 | −64,838.7 |
| V13 or SH, R2 | −70.8 | −708.2 | −7,081.7 | −70,817.3 |
| C10 or C14, R1 | +1.2 | +11.8 | +117.9 | +1,179.4 |
| C10 or C14, R2 | −4.8 | −47.8 | −478.3 | −4,782.6 |

Without normalization the 1,000-cycle errors are −74.82/−88.78 ms for V13 and SH and +5.18/−8.78 ms for the candidate. The earlier local prototype used 31,848 µs per cycle. The revised 31,840 reduces worst absolute ratio-adjusted error across both recordings from 9.18 to 4.78 µs per cycle. These are in-sample fits.

With an ideal phase reset on every received cycle, only one cycle of drift accumulates. In a ±250 µs same-index model requiring a successful hit to reset, a ten-cycle reset works in both candidate fits but both baselines exceed tolerance by cycle four. A 100-cycle reset still works for C14 R1, while C14 R2 exceeds tolerance by cycle 53 and misses its scheduled correction. This model excludes later scanning and modulo re-lock. Long unwrapped error is not a measured dropout duration. Drift applies after entry and is separate from the 63.668 ms difference in starting times.
