# SAYZON F35 research log — 2026-12-14

## Scope and status

This documentation-only checkpoint records the day's independent audit, responsiveness investigation, upstream-driver candidate, experimental return-link measurement, stock-capture analysis, upstream archaeology, and proposed interactive hardware research workflow. It is not a release, upstream submission, flight-readiness claim, or change to any production firmware. V10 remains frozen. Local diagnostic firmware and evidence packages are identified below; they are not implicitly present in this Git branch.

Evidence conventions: **bench** = operator-reported physical test; **capture** = stock RF capture analysis; **source** = upstream source or maintainer statement; **model** = calculation or simulation, not physical measurement; **proposal** = not implemented or tested. Claude's supplied reports are attributed as such. SHA-256 verification establishes file identity, not the truth of every report conclusion.

## 1. Starting point and audit

- Published V10 experimental firmware uses a legacy TX/current RX hybrid XN297 implementation and F35 battery telemetry. Preserve its binary, tag, release and provenance. It is not the clean upstream-driver candidate.
- Prior isolation showed current/current sluggish, legacy/legacy responsive, legacy TX/current RX responsive, current TX/legacy RX intermediate. This implicated the TX path but did not establish a specific RF or MCU mechanism.
- Independent investigation recovered/pinned reference binaries, core/toolchain/configuration and historical driver source. Claude reports byte-identical local reproduction of current and legacy controls, including the earlier 28/28 bench binary.
- D6 suppression was a no-op (byte identical to the current control); D1/D2 diagnostic counters were compiled out. Do not treat those as successful causal isolation. Driver function/disassembly comparisons and synthetic packet tests found matching encoded frames and decode decisions, not proof of equal on-air delivery.
- Current encoder was reported ~74.8 us versus legacy ~71.9 us. The ~2.9 us difference does not by itself explain the subjective control regression.
- Scheduler investigation found a pending-input forced Update_All path after more than 10 callbacks; the usual input processing opportunity requires an approximately 900 us gap. Frequent polling can disrupt callback/UART timing. This remains a plausible mechanism, not a demonstrated root cause; L0 and U0 have the same nominal poll grid.
- Corrected logic-analyzer interpretation must use the returned STATUS register value rather than the command-phase STATUS byte. A local TX_DS is not proof of aircraft receipt. IRQ attribution must avoid stale/multiple interrupt causes. Synthetic analyzer tests do not establish objective latency equivalence.
- A modeled alternating cold/warm timeout cycle was based on an unmeasured slow crystal startup. Do not promote it to a hardware finding; the observed TQly pattern argues against a strict every-other-slot timeout pattern under those tested conditions.

## 2. Clean upstream-driver responsiveness candidate

Operator bench observations (EDF disconnected):

| Build | Change | Reported result |
|---|---|---|
| L0 | Legacy XN297 reference | Very responsive |
| U0 | Current upstream XN297, 25 us polling | Sluggish |
| U1 | Avoid power-down by switching directly from RX to TX | Failed to establish control |
| U2 | Extended 2000 us TX deadline | Sluggish |
| U3 | Suppress F35 telemetry updates | Partial improvement |
| U4 | 95 us flight poll interval, acquisition unchanged | Very responsive |
| U5 | Additional early input processing callback | Slight sluggishness |
| U6/U7 | Poll phase / input sync proposals | Not validated on hardware |

U4 uses the unmodified current upstream XN297 driver. Flight slots remain 3970 us, two per hopping channel, four channels per 31760 us cycle. The nominal first poll is 125 us, later opportunities are 220, 315, 410, 505 and 600 us; the TX deadline remains 600 us and LISTEN is scheduled 700 us after RX entry. Bind/acquisition retains the original 25 us polling interval. Nominal timing is not measured hardware timing.

U4 plus V10 battery reporting was bench-tested and the operator reported completing the nine-item checklist: binding, control response comparable to U4/L0, A1/A2, reconnection and telemetry loss/recovery. A1 carries the battery-warning bit as good/bad; A2 conveys the upper nibble scaled by 17, not voltage or calibrated percent. At ~8.05 V, the external battery checker reported 80% and EdgeTX A2 displayed 13/15. These are different scales. Battery warning threshold, capacity curve and flight behavior remain unresolved. Existing freshness timeout is 252 slots (~1 s), ordinary reporting cooldown 26 slots (~10 Hz), warning changes eligible for immediate reporting.

Frozen local STM32 AETR candidate:
- F35_U4_battery_candidate.bin — 117684 bytes; SHA-256 cb8337f702f6acccc86fd8097e0a08d2e2339aa7787562788ac4f39dab583fcd.
- Do not replace V10 with this candidate until objective latency, range, failsafe and flight tests are complete.

## 3. Experimental link quality (r8/r9)

F35_LQ_experimental.bin adds a raw TX_LQI return-link metric exposed as EdgeTX TQly, with the U4 battery candidate's schedule and telemetry behavior retained. It counts at most one CRC-valid empty or one-byte response per opened RX window over 100 scheduled flight slots (~397 ms). Timeouts still count in the denominator. It is neither RSSI in dBm nor aircraft-reported forward-link quality. Dummy RSSI values must not be presented as measured strength. A stale displayed TQly can persist until the link-frame freshness path updates or the radio declares telemetry loss; do not promise a calibrated alarm.

- F35_LQ_experimental.bin — 117764 bytes; SHA-256 8570fb25bec920feb8d1429e0b105718bf28e0d0adf3ba54316ec89bf64bfc40.
- Bench observation: low RF power, close range TQly 24–26; another room approximately 13. Responsiveness remains good.
- r8 reports +80 bytes flash, unchanged BSS, no new RF operations or telemetry frames; not independently rebuilt in this checkpoint.
- Do not multiply by four based solely on the initial reading, change the denominator, optimize RX windows, or infer missing control packets from the raw return-link count.

### Stock response cadence — strongest explanation for 24–26

The r9 analysis found 3741 consecutive-slot one-byte/empty pairs on channel 27; the receiver PID advanced by one across 4795/4798 seven-slot gaps. Two December 13 sessions on channel 12 contained 14491 control packets and no observed replies. The December 9 channel sweep in r10 reported:

| Channel | Control packets | Observed replies |
|---|---:|---:|
| 12 | 198 | 0 |
| 42 | 94 | 0 |
| 27 | 129 | 197 (105 status, 92 empty) |
| 57 | 59 | 0 |

Counts reflect scanner sampling, not a synchronized all-channel capture. The strongest hypothesis is that the receiver responds in both slots on one hopping channel (status then empty), for two replies per eight control slots. With perfect reception, 100-slot windows contain 24, 25 or 26 responses depending on alignment, exactly matching the close-range observation. Under that cadence, 13 implies approximately half the expected return-link replies, not 13% control reliability. If empty replies were systematically rejected, the predicted ceiling would be about 12–13.

**Qualifications:** The two-bit PID wraps; a +1 increment does not exclude four intervening transmissions. The r10 multi-channel sweep strengthens the one-channel hypothesis, but neither the exact response cadence nor loss-free reception has been verified on the new module firmware with simultaneous RF-bus evidence. Close-range TQly is compatible with near-complete reception, not proof that U4 never misses responses. The reason U4 is responsive is still unresolved.

### Older channel-12 discrepancy (r10)

The longest December 10 telemetry capture F35_TELEMETRY(3).txt contains 85015 records on reported RF channel 12, including 81445 nine-byte controls, 1211 one-byte responses, 961 empty responses and 1375 bad CRC records. Earlier file versions overlap; never sum them as independent samples. The same TX identity 55 08 00 B1 FD also appears in the channel-27 captures.

Channel 12 replies early, becomes silent for a prolonged period without a logged rebind, briefly resumes, then ceases after a later rebind. Reported approximate times are 476 s, 1312 s and 1403 s; the timing parser needs the established CRC-timestamp correction before these are treated as exact. The dump C= field tracks the actual tuned channel; the separate logger metadata is not authoritative for RF channel.

A fixed TX identity or hop-table position alone does not explain all observations. Silence on one tuned channel does not prove that replies moved elsewhere; the aircraft could have stopped replying. Binding, receiver restart, aircraft state, control fields and adaptive channel selection remain hypotheses. Do not enable selective listening until channel choice and stability are established.

A future 128-slot window would span 16 complete cycles (508.16 ms), with 32 expected replies if the two-per-cycle cadence is universal. Normalizing by that expectation would avoid the 24/26 alignment oscillation. This is a proposal only. It does not require a fixed reply channel, but does require validating the expected count through operating states and transitions.

### Matched measurement binaries (r9, preserved in r10)

| Artifact | Bytes | SHA-256 |
|---|---:|---|
| F35_L0_LQ.bin | 118208 | 8cd95ba93a03a7eca03008ec24190f86d35e9b461a3b9f0653fb17c06cab2f5e |
| F35_U0_LQ.bin | 117604 | aa1e11f97214672a307903d0b755445086069a77c76388b4b976b16e05a36f61 |
| F35_U4_LQ.bin | 117620 | 89e62ce78e5b096037026e9494ea56255c8fc9c413b5faa2bf41f6844842507a |

Claude reports that disabling the measurement switch reproduces the corresponding original L0/U0/U4 binaries byte-for-byte. These are diagnostic counter builds, distinct from the battery+LQ experimental binary. Compare close-range and other-room TQly at matched power, geometry and conditions, along with responsiveness. No new hardware results for these three builds yet.

## 4. Upstream repository archaeology (r10)

The r10 investigation reports a full separate upstream history clone at 1056d13. Reference sources and maintainer comments:
- [F35 issue #1196, December 9 RF probing warning](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7556481694)
- [Issue #1145, counted-wait calibration method](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1145#issuecomment-5147108627)
- [Issue #1145, RX-to-OFF-to-TX rule](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1145#issuecomment-5147067222)
- [Issue #1145, receiver emulation methodology](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1145#issuecomment-5145141972)
- [Advanced native USB debugging](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/docs/Advanced_Debug.md)

Pascal warned against excessively probing RF chips during transmission/reception and recommended querying near the expected end of transmission. In #1145 he explicitly describes how he calibrates a fixed wait: count iterations of a bounded TX completion loop, increase the scheduled delay until no extra iterations are needed, then comment out the loop. His example uses a 500 us bounded spin and debug output. This is not an instruction to leave a tight polling loop in production.

| Protocol precedent | Reported approach |
|---|---|
| SGF22 | Fixed scheduled phases; disabled completion loop; repeated payload where appropriate |
| Kamtom | Fixed 650 us write time, then OFF to RX |
| V761 | Fixed 450 us write time, bounded check, direct TX to RX |
| OMP | Fixed 850 us write time, bounded check, direct TX to RX, telemetry on selected packets |
| Bayang | Delayed completion check; direct TX to RX |
| F35 U4 | Frequent scheduled polls from 125 us, short receive window |

The r10 survey found most comparable protocols use 2–4 callbacks per period rather than F35's larger number. It distinguishes a fixed wait followed by bounded polling from repeated scheduled queries during active TX; it does not claim no upstream code ever polls.

Important shared-driver contracts reported in r10:
- XN297_SetTxRxMode has the 130 us delay commented out since 4a626ea (2021). Protocol scheduling must account for settling.
- NRF_CE_on/off are no-ops in the relevant board definitions. Physical CE wiring on this particular module still requires confirmation.
- A mode change clears STATUS; inspect RX_DR/read data before switching modes.
- TXRX_OFF writes CONFIG=0 (power-down). TX_EN and RX_EN set PWR_UP and their appropriate mode. Account for oscillator startup and TX/RX transition.
- Pascal explicitly recommends RX -> OFF -> TX; U1's RX -> TX violated that convention. This is a plausible explanation of failure, not hardware-proven.
- Direct TX -> RX has upstream precedent and avoids an unnecessary power-down in our short reply-turnaround interval. Do not insert OFF indiscriminately.
- A 5-byte enhanced receive width is compatible with software decoding of 0- and 1-byte logical replies; physical reception remains subject to hardware measurement.
- New enhanced payloads advance the 2-bit PID; REUSE_TX_PL preserves PID. Stock F35 paired control transmissions have sequence +1 and PID +1 (not exact retransmissions). Preserve current semantics.
- The emulated packed PCF occupies 10 bits (including leading padding) in this encoding; do not confuse it with the native Nordic 9-bit PCF.
- Driver commits d3293af and 91199e1 change CRC/whitening computation, not explicit RF timing. Other historical references: 9356e76 (zero-length enhanced packets), 2918e63 (reuse payload), dfcf3f5 (Si24R1 power compatibility), ecfe179 (read RX status before mode change). See r10 for detailed evidence and protocol matrix.

## 5. Physical RF timing and module hardware

Nordic nRF24L01+ product specification v1.0, Table 16/Figure 25: standby-to-active and TX-to-RX settling maximum 130 us; power-down startup up to 150 us with external clock or 1500 us with the specified crystal configuration. The exact IRX4 Plus RF silicon and front-end revision have not been identified physically. Historical 4-in-1 designs can contain Nordic-compatible silicon, including Si24R1, and external PA/LNA switching circuitry. Do not assume that any specific clone or amplifier is fitted to this unit. Panchip XN297L guidance about SPI activity degrading RF signal is relevant as a hypothesis, not proof of the same effect on this module.

R9/r10 estimates: the 9-byte F35 application payload becomes an 18-byte FIFO payload, with estimated 24-byte complete emulated on-air frame (~192 us at 1 Mbps). Approximate SEND preparation/upload end ~145 us + settling up to 130 us + airtime 192 us gives a nominal warm completion estimate ~467 us. Actual upload end, transition timing and startup are unmeasured. 130 us is a maximum, not a minimum; 467 us is neither a proven earliest completion nor a universal fixed wait.

R10 reports 3816 stock replies with control-to-reply timestamp differences 456–510 us (median 482 us); inferred post-TX reply onset ~300–330 us and detection-lag budget ~150 us. These estimates are contingent on scanner timestamp semantics, corrected bad-CRC time reconstruction and actual frame timing. A delayed first check can miss early replies; preserving nominal deadlines does not guarantee identical RF behavior.

Native hardware ACKs are less likely given reply-channel pattern, independent PID and measured timing, but not conclusively ruled out. U4's reduced polling is consistent with Pascal's warning; it does not explain why legacy L0 is responsive despite the same nominal grid as U0. Direct SPI-induced RF effects, scheduler/UART effects, radio power history and RX turnaround need independent experiments.

## 6. Prioritized bench experiments (not production changes)

1. **E1 — Measure/calibrate TX completion.** Use the existing logic analyzer with verified connections (CSN/SCK/MOSI/MISO, optional RF IRQ and serial/servo signals), comparing L0/U0/U4/LQ. Measure real upload end, TX completion, RX transition, RX availability, timeouts, per-slot and per-channel replies. Use corrected analyzer and avoid claiming exact TX completion from ambiguous shared IRQ.
2. **E0 — Stock channel selection.** Repeated four-channel sweeps with no power cycle, rebind tests and aircraft-only power-cycle tests. Log state, identity, hop, control sequence, and capture gaps. Single-channel captures cannot prove an instantaneous channel switch. Reuse corrected XN297Dump timestamp reconstruction.
3. **E2 — Delayed initial checks.** Candidate 505/600 us opportunities only if hardware calibration supports them. Keep upstream driver, 3970 us cadence, 600 us deadline, acquisition and telemetry semantics. Test early callback/no-SPI matched variant to separate RF reads from scheduler effects; acknowledge altered detection latency/idle windows as confounders. Do not assume all omitted polls would fail.
4. **E3 — Calibrated 3-callback scheduling.** Consider only after E2/measurement. Preserve safe RX turnaround, packet cadence and binding.
5. **E4 — U1 first-flight trace.** Diagnose RX-to-TX transition failure without reusing U1 in production.
6. Validate range, motor failsafe, objective control latency and eventual controlled flight before any promotion. EDF disconnected for bench work. No release, selective listening, normalization or upstream submission now.

## 7. Proposed native USB research instrument

The day's final design direction is a separate, stripped-down bench research firmware rather than repeated one-off flash builds. This is a proposal, not an implemented interface.

**First milestone: Pascal-style timing calibration.** Use IRX4 Plus native USB debug support and a Windows Python/pyserial controller. Firmware makes a completion check after a configurable wait, optionally counts bounded additional checks, records timing/timeout/response statistics, and emits aggregated summaries outside RF-critical intervals. Verify whether the native USB implementation permits bidirectional commands and establish measurement overhead; debug output can perturb scheduling. Retain a no-instrumentation control.

**Second milestone: interactive F35 research engine.** Host uploads validated profiles and bounded experiment parameters (initial delay, poll interval, deadline, RX window, payload masks, address/hops, PID/sequence, permitted response rules). The STM32 executes microsecond-critical packet generation, response matching and state transitions locally; USB and Claude must never sit in the 3970 us real-time control loop. Python manages connection, command validation, event logs, baseline/variant comparison and reproducible experiment IDs. Claude interprets completed bounded experiments and chooses the next one.

**Third milestone: stock receiver emulation and passive monitoring.** Pascal's #1145 technique suggests emulating our own receiver to study how our original TX reacts to controlled replies; useful for binding, battery display and flags. Start with known-good F35 profile and narrowly scoped single-variable overrides. A generic bytecode or complex rule engine is optional and should follow a feasibility/RAM/flash review, not precede a working minimal calibration tool.

Bench-only constraints: owned/authorized hardware, EDF physically disconnected, safe throttle and control bounds, explicit arming, finite run duration, stop command, disconnect watchdog, safe fallback, restore baseline and separate production images. Keep raw captures and configuration snapshots; never automatically publish or overwrite flight firmware. No host-side AI safety or timing assumptions should replace hardware-enforced bounds.

## 8. Related open protocol and hardware questions

- Stock transmitter MCU leading candidate CW32L010F8P6 based on package marking and continuity/pinout; not positively identified. Candidate SWD mapping is a read-only investigation, no protection bypass or writes. Do not claim firmware extraction.
- Battery warning semantics and actual level curve, unknown B0/B5/B7/B8 fields/trim selectors, six-byte acquisition-related traffic, middle identity byte effect on hop selection and manual-mode throws remain open.
- Preserve scanner timestamp bug correction and byte-exact original capture provenance. Do not count overlapping logs as independent evidence.
- Maintain separation between upstream protocol implementation, diagnostic firmware and original RF evidence.

## 9. Evidence/provenance and handoff

Repository anchors:
- Capture-analysis base: 3f0f061f0cb5639c451bcd50139d3405dde2d043 (December 13 original capture archive import).
- V10 published source/tag commit: 920a281a27b43dfaf6f6ff09452893338d5e4c53; release notes branch b05d6878be6320440b20925fcae74d482f725245.
- Prior upstream candidate: cac628697a4935f563d587900c8ae41d4c31b6e6.
- Prior diagnostic isolation notes: 5690111f359c561838908beaf8806c373562d571.

Local supplied evidence archives:
- F35_CONSOLIDATED_REPORT.md (early December 14 investigation; later r9/r10 qualify its startup assumptions).
- F35_upstream_driver_investigation_r3 through r8, F35_bench_kit_r8.zip (candidate, LQ, analyzer, tests, sources/disassemblies as supplied).
- F35_TQly_investigation_r9.zip, SHA-256 7232081e1bbc2e2e0a6e0eff1a99907de3f5f826836a9e892f9d1c03ee16f902.
- F35_upstream_forensics_r10.zip, SHA-256 086e82c02766fcdb7fd10af0a19e19d038cbb12b5e9df4c76dd5c09fd43a8872.
- r10: upstream_forensics/UPSTREAM_FORENSIC_REPORT.md, protocol_matrix.csv; tqly_investigation/TQLY_CEILING_AND_RF_TIMING.md, TELEMETRY_CHANNEL_SELECTION.md, stock_cadence scripts, acceptance_builds with configs/diff/ELFs/binaries.
- All 18 entries in the two r10 manifests were checked successfully during this checkpoint. The two standalone candidate BIN hashes above were also computed. The complete local archives, raw binary builds and independent upstream-history clone are not uploaded by this documentation-only checkpoint. This checkpoint does not independently rebuild all firmware or rerun all capture scripts.

**Next action:** obtain empirical completion timing following Pascal's method, and prepare a feasibility review of the interactive native-USB bench instrument. Keep the responsive upstream-driver candidate frozen until tested. The goal is to use established upstream contracts and measured hardware behavior, rather than guess another polling interval.
