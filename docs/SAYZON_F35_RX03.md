# Aircraft 1 identity validation and RX 03 investigation

December 9, 2026. Operator-reported bench results, FrSky Q X7 / external iRangeX IRX4 Plus. Tested commit f192b16258fbab0b4455826c43a0eb38d99c3ca1. Addresses below are driver outputs checked on the host. No instrumented trace of this bench run was supplied. One aircraft is available.

| RX | Identity | Address suffix | Row | Bind | Controls | Receiver power-cycle reconnect |
|---|---|---|---:|---|---|---|
|00|08 00 92|14|4|PASS|PASS|PASS|
|01|08 00 B1|FD|0|PASS|PASS|PASS|
|02|0D 00 92|D4|4|PASS|PASS|PASS|
|03|08 01 92|01|4|FAIL|Untested|Untested|
|04|09 00 92|7F|0|PASS|PASS|PASS|

## What changed

In Multiprotocol/SGF22_nrf24l01.ino, F35_select_identity indexes by RX_num at init. F35_build_bind_packet copies all three bytes into offsets 5–7 in both packets. Relative to 00, only offset 6 changes in A0 and A1 (00 to 01). The bind RF address C7 95 3C BB A5, C=28, response width, callback schedule and confirmation count stay identical. Full flight address changes from 55 08 00 92 14 to 55 08 01 92 01. F35_start_flight installs it for TX and RX after the 14th A1. SGF22_set_hops uses only the two outer bytes, so both slots use 24,55,39,71. Flight payload construction has no identity input. The serial model selector recognizes the change between slots 00 and 03. Host regressions and the committed binary checksum passed again. These checks cover the intended bytes and states; operator-observed bind failure does not locate the state in which contact was lost.

If A0 repeats without a valid empty response, investigate A0 acceptance or the return path first: the flight suffix has not yet been used over RF. If the module sends A1 and enters flight, investigate A1 interpretation, flight address and receiver acceptance. An A1 burst proves the module advanced, not that the aircraft accepted A1. Scope for an incidental failure remains because trial count, LED sequence and an RF trace were not supplied.

## Existing evidence

Re-ran tools/sayzon/audit.py against the pinned full October archive and tools/sayzon/december.py against the December originals. October has one complete enhanced bind identity across 10165 A0, 64 A1 and one 51. December has three complete A0 with 08 00 B1 and no complete A1. Both observed stock flight addresses have middle 00. Repeated packets do not add independent identities. No captured stock exchange supplies a nonzero-middle rule or a compensating bind field.

The non-F35 SGF22 path sends two identity bytes in offsets 2–3 and uses them for the shared five-row calculation; CX10 has a subtype-specific forced-ID override. Neither supplies an F35 middle-byte rule. XK2 uses a different address layout with a fixed CC tail. The generic SGF22 row calculation accepts every pair, including 00/FF and sums above 255; no F35 code filters those endpoints. Physical evidence spans first bytes 08,09,0D, last bytes 92,B1, and rows 0/4 only. No endpoint, overflow-case, or rows 1–3 hardware validation follows from enumeration.

In Multiprotocol/XN297_EMU.ino, SetTXAddr bounds length to 3–5 and copies all bytes. The nRF emulation programs a fixed preamble into the hardware TX address. WriteEnhancedPayload reverses the logical address and XORs the scramble sequence, then generates the separate enhanced frame CRC16 over encoded data and PCF bits. SetRXAddr applies the matching reverse-index scramble. XN297Dump checks enhanced frame CRC independently, unscrambles and reverses the address for display. The inspected code has no content rejection for repeated bytes or 01. The encoded address changes from F7 23 4B E2 D0 to E2 23 4A E2 D0: the printed suffix 01 is transmitted here as E2. An undocumented receiver rule remains possible. This path does not turn the candidate address CRC-8 into a native radio address check.

## Minimal decision matrix

First repeat 00 → 03 → 00 on the **existing binary**, aircraft power off between slots, EDF disconnected. Record acquisition, actual controls and reconnect separately. If 03 succeeds on independent cold starts, record variability before changing the protocol. If baseline fails, stop interpreting other slots.

If 03 fails consistently, reserve the following two additional receiver numbers in **one proposed build** retaining 00–04. The f192b162 binary maps 05 and 06 to baseline; it cannot run these proposed slots.

| Proposed RX | Identity / address suffix | Row | Discriminator |
|---|---|---:|---|
|05|0D 01 92 / C1|4|Compare with passing 02. Same outer bytes and row, nonzero middle without suffix 01 or duplicate logical bytes.|
|06|20 00 93 / 01|4|Conventional zero middle and suffix 01, all five logical address bytes distinct. New outer pair is a residual confound if it fails.|

Run `python3 tools/sayzon/rx03.py` from the repo root. Across 65536 zero-middle pairs, exactly 256 yield suffix 01, including 51 on row 4 and 49 on row 4 with five distinct bytes. The script selects 06 by minimum outer-bit distance from 00 among those 49 (numeric tie break). Another untested nonzero-middle vector is 09 01 92 / 6A on row 0.

* 05 fails, 06 passes: prioritize middle-byte interpretation. Suffix 01 alone is compatible on this receiver.
* 05 passes, 06 fails: middle 01 can work. Investigate a suffix-dependent failure versus an outer-ID constraint. A failed 06 alone cannot establish a suffix ban.
* Both pass: neither single condition is sufficient. Prioritize the specific combination, duplicate-byte pattern, or intermittent acquisition in 03.
* Both fail: neither variable is isolated by the outcomes. Localize the failed stage before adding permutations.

Prefer a phase indicator in the proposed image, or a short targeted bind-channel observation only if phase remains unknown. If 03 reliably reaches A1, a conditional split test can hold A0/A1 at 08 01 92 but transmit the known 00 flight address (middle and CRC reset together). Success supports a difference between advertised bind fields and flight-address construction; failure is ambiguous. If acquisition fails before A1, keep the known 00 A0 and vary only the A1 middle on a subsequent trial with the baseline flight address. Compare against a passing 00 run. These are contingency tests, not initial matrix slots.

## Upstream scope

On Aircraft 1 both stock configurations and both generated zero-middle configurations support bind, controls and reconnect. This supports a two-byte generator with fixed middle 00 as the narrow upstream candidate. Keep capture observations, mathematical coverage and hardware coverage distinct. Nothing here establishes the cause of 03, general receiver compatibility, or validity of every pair. No firmware changes are part of this investigation.

## Operator follow-up — bind indication and identity isolation

On RX 03 the operator sees binding stop when the aircraft powers on, with no subsequent control. Treat this as a power-correlated indication, without assuming an observed A1 or flight frame. In the ordinary driver path, a CRC-valid empty response on the common bind address starts 14 A1 sends. The module marks bind done locally and installs the selected flight address without awaiting receiver confirmation of A1 or a working flight link. The cancellation path can also clear the bind flag. The original FAIL records an unsuccessful usable bind; control was subsequently reported absent.

Apparent cross-control between slots is an unverified observation. Selecting another diagnostic slot reinitializes the driver into A0 acquisition, even without pressing Bind. Ordinary slot changes therefore conflate fresh pairing with flight-address isolation. Receiver-only power cycling on a continuously transmitting slot establishes same-slot reconnect only. Slots 00–04 use distinct flight addresses; numbers 05–63 fall back to 00 in this binary.

Prioritize phase visibility before further address permutations. A module-side latch for empty-response accepted, A1 burst complete, flight sends started, or cancelled would separate the paths. To test isolation on one aircraft, use a diagnostic flight-only switch with both bind packet types suppressed during the comparison. Establish control at 00, keep aircraft power continuous, switch only the flight address to 02 (same hop row), then restore 00. Use a distinctive repeated stick movement in each interval. Record recovery, and separately verify the diagnostic sent zero bind frames during both switches. This is a proposed experiment; the tested binary cannot perform that clean comparison.

## Exact bind completion audit of f192b162

Line numbers below refer to Multiprotocol/ at the tested firmware commit.

1. SGF22_nrf24l01.ino:472–489 accepts a zero-length enhanced response in the A0 receive window. This sets CONFIRM_A1 and both counters to 14 and schedules the first A1 after 100 microseconds. Binding remains indicated. With no accepted response it retries A0.
2. Lines 492–498 submit one A1 on each callback (nominal interval 15,910 microseconds) and decrement the local remaining count. On submission 14 the count reaches zero and the same callback immediately calls F35_start_flight. The A1 branch neither polls TX completion nor opens a receive window. The source proves the order of software submissions; final A1 airtime/completion was not measured.
3. Lines 201–210 set BIND_DONE **first** (line 203), then set the five-byte TX address (204), set the RX address with one-byte receive payload width (205), reset flight sequence/hop and select FLIGHT_SEND (210). RX 03 supplies 55 08 01 92 01. Line 498 still returns the bind period, so first control submission occurs at the next callback (500–501), nominally 15.910 ms after final A1 submission. Scheduled delay from accepted A0 response to address switch is 100 + 13 × 15,910 = 206,930 microseconds.
4. Multiprotocol.h:636–638 defines BIND_DONE as setting internal protocol_flags bit 7. Telemetry.ino:125–157 emits status bit 0x08 for bind-in-progress on the active protocol when not waiting to bind. After BIND_DONE the next such status omits 0x08. Status reporting is separately scheduled (Telemetry.ino:911 onward); Q X7 screen update time was not measured.
5. Cancellation can produce the same end indication: Multiprotocol.ino:766–775 requests early termination for SGF22 by lowering bind_counter to 2 when above 2. SGF22_nrf24l01.ino:443–446 detects a counter mismatch; F35_cancel_bind (239–245) disables RF and sets BIND_DONE without installing the flight address. A request at an already matching count of 2 cannot be distinguished this way.

There is no verification that the aircraft received or accepted any A1, changed to the selected address, or responded to the first control. A0 response, local completion, and working surface control are separate observations. Both normal completion and cancellation can account for the end indication; no receiver trace establishes which happened in the reported RX 03 run.

## Completed 00 → 03 → 00 repeat

December 9, operator report on Aircraft 1: “00 works 03 does not 00 works”. Both flanking baseline attempts worked, and the RX 03 failure recurred. This repeat reports overall operation; the bind display, receiver power-cycle reconnect, and individual RF phases were not separately reported for these three attempts. Do not repeat the same sequence solely to establish reproducibility.

Next discriminator: expose the last phase reached on the module. The MULTI status payload already has an eight-byte current-subtype name in Multiprotocol/Telemetry.ino. A diagnostic-only build could use this field to distinguish acquisition, confirmation, flight and cancellation and retain whether an A0 response was accepted across cancellation. Check the display on a working baseline before interpreting RX 03. A flight marker would establish local submission of all A1 packets and installation of the flight address; receiver acceptance remains unknown. This repeat does not test cross-identity isolation.

## Second evidence audit after bracketed repeat

Scope: checksum-pinned complete October ZIP (31 raw RX streams), both December originals, the reported Aircraft 1 runs, tested driver/framework/radio code and host regression, plus historical implementation-trials notes at 18d7037. None of the stock logs records the diagnostic RX 03 failure. The checked firmware hash still matches SHA256SUMS. The C++ regression passes but mocks the radio and sets the A0 reply itself. It cannot verify what the receiver accepted.

**Overlapping evidence.** Group complete enhanced bind-address payloads by original upload, retaining file order. In 030108 the sequence is 573 A0, empty, another 21 A0, empty, four observed A1, one 51, empty. Thus an empty packet on the stock bind address did not always coincide with an immediate transition. The passive log cannot identify sender, intended peer or what the stock TX heard. In 040813 the entire A0/A1 line streams from 035508 and 040544 occur as contiguous subsequences, including PID and printed intervals. Of the 64 lexical A1 lines at least 24 are duplicated across uploads; at most 40 remain after removing just these overlaps. Neither a missed A1 nor a rare 51 count establishes receiver behavior. The historical trial only proposed an optional 51; no RX 03 trial result was found there.

**A missing hypothesis: hop selection.** Firmware's middle-independent row 4 is verified as an emitted configuration on the host. It is not a measured receiver expectation for any nonzero middle. For example, using the unsigned three-byte identity modulo five (retaining the same outer-byte carry adjustment) also fits every tested zero-middle row because 256 and 65536 both equal one modulo five. For 08 01 92 it predicts row 0 instead of 4. This is an example of non-identifiability, not a decoded stock algorithm. Four passing slots do not exercise the overflow branch or distinguish these two models. If flight sends are established, changing only the hop row for RX 03 while keeping A0, A1 and the full flight address identical is a useful conditional test before attributing failure to CRC or reserved fields.

**Two routes to cancellation.** In Multiprotocol.ino the serial Bind falling edge calls End_Bind. The configured channel-bind feature (_Config.h ENABLE_BIND_CH, channel 16) can also call it when serial AutoBind is enabled and the channel crosses from previously high to below the low threshold. The high edge requests reinitialization. No record of AutoBind, CH16 or serial bind edges during the failed run was supplied. These conditional paths are shared across identities; neither proves a slot-specific defect. Distinguish A0 waiting, ACK accepted, flight started and cancellation, and latch cancellation cause if possible. A temporary A1 display alone could be missed between module status updates.

**Same-address and same-row questions are different.** The nRF backend's TX register uses a common emulation preamble across IDs. XN297_WriteEnhancedPayload inserts the reversed, scrambled logical address in each transmitted frame, so a common hardware TX_ADDR does not make all five logical addresses equivalent. Cross-control remains unmeasured without suppressing pairing during a flight-only address switch. For a second same-outer-byte candidate use 08 02 92, suffix 3E, nominal row 4. Its predictions also depend on the middle-independent row hypothesis.

Reproduction: run the commands in the October archive audit and December report, tools/sayzon/{hop_rows,rx03}.py and the diagnostic README host test. To check overlap, take each named raw upload's lines containing both "Enhanced pid" and "C7 95 3C BB A5 P(8)" in original order; join with newline and test contiguous containment in the same filtered 040813 stream. This comparison is limited to bind lines. No new capture or firmware change was needed for this audit.
