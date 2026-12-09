# Identity experiment matrix
Pascal's Dec 9 hypotheses, not decoded facts. Use isolated test branch and motor-disconnected bench tests. Do not modify released firmware.
## Formula
A0 = A0 09 0B 81 00 B5 B6 B7; A1 = A1 00 00 00 00 B5 B6 B7.
Candidate flight address = 55 B5 B6 B7 ((A0[1]+A0[2]) & 255).
Candidate hop index = (((B5 << 8) | B7) - (B5+B7 > 255 ? 1 : 0)) % 5, using upstream unsigned arithmetic. Table decimal rows 0:12,42,27,57; 1:15,45,30,61; 2:18,49,33,65; 3:21,52,36,68; 4:24,55,39,71.
## Minimal matrix (calculated vectors; not tested)
| ID | B6 | suffix | row | objective |
|---|---|---|---|---|
|08 92|00|14|4|baseline|
|0D 92|00|14|4|different address same row|
|09 92|00|14|0|different row, predicted|
|09 92|00|14|4|same changed ID, original row control if necessary|
|08 92|01|14|4|middle-byte participation, optional|
|0A 92|00|14|1|replication|
|0B 92|00|14|2|replication|
|0C 92|00|14|3|replication|
To distinguish byte order choose vectors after offline enumeration: 256 mod5=1, so swapping B5/B7 cannot distinguish the SGF22 row formula (overflow correction symmetric). Do not waste hardware tests on this alone.
Suffix tests with original ID/hop: A0[1:2] 08 0C sum14 (same-sum control), 0A 0B sum15 with suffix15 vs14, 09 0C sum15 independent input, 08 0B sum13 if needed. A1 bytes1–4 remain zero. Other A0 fields may impose constraints; failure alone cannot disprove sum rule.
## Test order and decision rule
1. Sole remaining stock TX: aircraft off, XN297DP 63 subtype1 (1 Mbps), RX number5, option28. Capture A0. If new identity obtain actual flight address and Auto subtype3 hop scan; if same, cannot establish physical provenance. Preserve original captures.
2. Known baseline, one aircraft powered, other transmitters off. Verify actual controls with EDF disconnected.
3. Same-row changed ID; if fails, restore baseline, log ACK vs A1 vs actual controls; inspect targeted RF only if needed. If succeeds, proceed different row. Compare same changed ID with original row if predicted row fails or to discriminate.
4. Suffix experiment only after baseline and identity results; change one factor at a time, rebind cold. Repeat success on both aircraft; restore stock pairing and verify.
5. Separate RF polling/cancellation changes from identity tests. No flights with unvalidated configurations.
## Record template
Date UTC, aircraft ID/revision (if known), TX/module, firmware commit/hash/build profile, selected config, A0/A1 bytes, address, hop row/list, bind ACK observed?, A1 completed?, actual surface response?, cold restart/reconnect?, baseline restored?, logs with exact source and limitations. Mark PASS/FAIL/INCONCLUSIVE separately. Stop if baseline fails. A bind indication alone is not control success.
