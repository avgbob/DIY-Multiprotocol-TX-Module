# SAYZON F35: roadmap toward upstream integration
Updated 2026-12-09. Start with [agent handoff](SAYZON_F35_AGENT_HANDOFF.md), [evidence ledger](SAYZON_F35_EVIDENCE_LEDGER.md), and [experiment matrix](SAYZON_F35_IDENTITY_TEST_MATRIX.md).
## Objective and priorities
P0: generalize pairing identity, flight address and hop generation (Pascal's explicit merge blocker).
P1: delayed initial TX polling, shared elapsed timer and state logic, normal framework bind termination, memory/code reduction, reconnection and failsafe validation.
P2: telemetry, automatic stunt and trim parity. P3: find-aircraft and receiver revision compatibility. Optional features must not obscure core integration.
## Milestones (unchecked = not yet reproducibly verified)
### 1. Existing archive — offline
- [ ] Obtain original 35-file ZIP; verify manifest SHA-256 for every original; preserve raw bytes.
- [ ] Create versioned parser and normalized packet dataset with file/line, address, channel, payload length, bytes, PID, printed PCF flag, raw interval, CRC outcome and capture boundaries.
- [ ] Audit every A0/A1/51, all addresses and all payload lengths; search identities and cold-start variation.
- [ ] Reconstruct control sequence, high bit, paired hop phases and missing slots; quantify ambiguity.
- [ ] Audit all channel endpoints, modes, auxiliary transitions and trim fields.
- [ ] Reproduce all status/empty-response counts, phase/PID relationships and burst statistics; account for sniffer loss and bad-CRC timestamp semantics.
### 2. Related protocols — offline
- [ ] Compare upstream SGF22/F22S/J20/T28, XK2/P10, other enhanced XN297 and persistent bind implementations; cite exact revisions.
- [ ] Audit historical issues and commits, manufacturer Panchip documentation, Chinese and other language aircraft manuals; distinguish same chipset/protocol from similar features.
- [ ] Compare original XN297Dump source to latest-test source/build: CRC, whitening, enhanced framing, FIFO, timestamps, serial throughput, STM32 compatibility. Identify actual build provenance before claiming improvements.
### 3. Identity mathematics and test firmware — offline
- [ ] Enumerate 65,536 two-byte identities using exact SGF22 formula, both byte orders, overflow branch; select discriminating vectors.
- [ ] Implement isolated identity tester branch from pinned working baseline, selectable known baseline, alternate IDs, hop override, A0 fields and suffix override; log active config.
- [ ] Host regressions: baseline byte equivalence, expected A0/A1/address/hops, control sequence and cadence, bind behavior; record test commands/results.
- [ ] Compile STM32 IRX4 Plus target; record build flags, binary SHA-256, size, limitations. Do not label host tests as hardware validation.
### 4. Minimum hardware tests
- [ ] Capture A0 from sole remaining stock transmitter with aircraft off; identity of physical transmitter unknown. If different, capture A1, flight address and hops. If identical, do not assume same physical device.
- [ ] Baseline then same-row identity, different-row identity, suffix discriminator; see matrix. Record binding and actual controls separately; capture RF only when needed to discriminate.
- [ ] Repeat successes on both aircraft; cold starts, restore original pairing, verify reconnection. Request independent stock capture from TJ only with user approval.
### 5. Integration
- [ ] Calculate/measure TX airtime, delay first poll without missing ACK; separate timing changes from identity tests.
- [ ] Consolidate elapsed timer and duplicate TX/RX logic; apply Pascal's bind-end guidance; preserve regression behavior otherwise.
- [ ] Optimize storage/code, reuse SGF22 generator, confirm target build and hardware regression.
- [ ] Motor-disconnected failsafe/reconnect bench tests; prepare clean upstream review package with evidence, unresolved items and exact builds.
### 6. Extended research
- [ ] Decode status via voltage vs RF vs operating-state tests only after offline audit; no raw byte as calibrated voltage.
- [ ] Isolated stock stunt/hover and find-aircraft tests only if archive cannot resolve; distinguish press duration, throttle, stick state.
- [ ] Validate trim and receiver revision differences.
## Branch strategy
Existing v7 release immutable rollback; v8/PR4 baseline untouched. This branch (sayzon-f35-capture-analysis) holds roadmap, evidence and future reproducible analysis. Proposed, not yet created: sayzon-f35-identity-experiments, sayzon-f35-rf-optimization, sayzon-f35-telemetry-research, sayzon-f35-upstream-candidate.
## Capture gate
Before requesting hardware: state question, existing evidence checked, competing hypotheses, smallest discriminating experiment, expected outputs and stop condition. New capture is not required for every successful control test. All initial active tests with EDF electrically disconnected, aircraft secured, one transmitter/receiver pair powered at a time. Never infer flight safety from bench controls. No upstream posting/merge without owner direction.
