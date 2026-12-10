# SAYZON 40 mm EDF F-35 — battery telemetry investigation

Date: 2026-12-10
Investigator: Joseph Feinstein (avgbob / Mister Gassy)
Status: Provisionally complete reverse engineering; experimental implementation approved for further bench testing. Not a calibrated voltage specification or flight validation.

## Scope and setup

Independent of the XN297 responsiveness regression. Stock transmitter and aircraft, passive XN297Dump on Q X7 / iRangeX IRX4 Plus, COM4 at 115200 baud, 1 Mbps, five-byte address. Flight address 55 08 00 B1 FD, known hop row 12/42/27/57. Nine-byte control packets end in 10 42; one-byte enhanced replies carry candidate battery status. Empty replies are not battery measurements.

## Physical observations

- Initial 2S pack measured approximately 7.7 V; at 7.55 V no audible alarm was reported.
- Audible warning subsequently observed with recovered pack voltage 7.50 V and estimated loaded voltage near 6.5 V. Meter/audio were not synchronized to the RF log; this is not a measured warning threshold.
- Stock LCD battery icon decreased during EDF operation and displayed three of four bars in the low-battery session.
- Repeated audible warning with same pack at reported 7.25 V; the capture did not decode bit 0 set during this repeat.
- Unplugging the aircraft receiver stopped the beeping. Connecting a higher-voltage 3S pack restored all four LCD bars. This is a historical observation, not a recommendation or evidence of 3S electrical compatibility. Subsequent tests should use only rated supply voltage and motor stopped.
- Taken together, these observations strongly support the LCD reporting aircraft battery status. No further discharge is needed.

## Capture audit

Counts independently recounted from the original text files, decoding BOM where present. Filter: enhanced decoded records at address 55 08 00 B1 FD, grouped by channel and declared payload length. Only one-byte payloads count toward the battery histogram. Counts are decoded observations, not true RF delivery rates.

| Capture | Lines | P(9) | P(1) | P(0) | One-byte values |
|---|---:|---:|---:|---:|---|
| F35_TELEMETRY.txt | 9729 | 8354 | 639 | 522 | C0:574 B0:58 A0:7 |
| F35_TELEMETRY(1).txt | 54535 | 51584 | 1163 | 922 | C0:1067 B0:86 A0:9 90:1 |
| F35_TELEMETRY(2).txt | 67945 | 64791 | 1174 | 932 | previous + B1:11 |
| F35_TELEMETRY(3).txt | 85076 | 81445 | 1211 | 961 | C0:1067 B0:86 A0:9 90:1 B1:48 |
| F35_Continued_Discharge.txt | 10769 | 10724 | 7 | 3 | A0:3 B0:1 90:3 |
| F35_CHARGED_BATTERY.txt | 24965 | 24767 | 7 | 3 | same seven; no new telemetry |
| F35_4BAR_20261210_160909.txt | 5640 | 5509 | 3 | 1 | F0:3 |
| F35_4BAR_20261210_160909(1).txt | 9154 | 8430 | 286 | 224 | F0:286 |

The first four captures are cumulative; do not sum them. Byte-prefix comparisons confirm (2) is an exact prefix of (3), Continued_Discharge is an exact prefix of CHARGED_BATTERY, and the initial 4BAR file is an exact prefix of its (1) extension. Names do not necessarily delimit battery changes. The P(9) count for the final 4BAR capture includes all matching channels, including incidental channels outside the known hop row; these are not evidence of additional hops.

### SHA-256 of original captures

- F35_TELEMETRY.txt: c38ee53e2ebc36c919bd8bccdc33496f771650591cbe66473bd9edec40fa34ca
- F35_TELEMETRY(1).txt: 8088ed594d376134d6049db69f5e436df3f29707977f67b43902fa7d5b2ea995
- F35_TELEMETRY(2).txt: 1211c0f5b365911bfb5885d692824dfe7cc8e1f697f4e045f5302bf172a89bec
- F35_TELEMETRY(3).txt: 90d3406ded3b78094d4238750acdc0c036dc0545450a8f97f9a8e94aa9310118
- F35_Continued_Discharge.txt: dcbc978f979f313d9fa7190930b3b8b8bd864b6b5e0d1eba5a35da6518bf81b0
- F35_CHARGED_BATTERY.txt: 3171fe16f66ee6d3f19a3baa4b50701ed7d17e79423796f85fa326fc186fc6cc
- F35_4BAR_20261210_160909.txt: 675940e4baa245d1a032ac9cf6509ec3ec94e0116ed5c698aaac2588795a8c9a
- F35_4BAR_20261210_160909(1).txt: 73ec4ad2d0bee797eb11050245221df6fe0a24e563efb79692f16380865c7a98

Original logs retained locally; this commit contains documentation, not raw logs.

### Packet evidence

In F35_TELEMETRY(2), first B1 line 67652, last line 67943; all eleven followed captured throttle 01. Example (lines 67651–67653):

```
RX: 27842us C=12 Enhanced pid=1 S=Y A= 55 08 00 B1 FD P(9)= A0 01 80 80 7F 14 00 10 42
RX:  4451us C=12 Enhanced pid=3 S=Y A= 55 08 00 B1 FD P(1)= B1
RX: 27364us C=12 Enhanced pid=1 S=Y A= 55 08 00 B1 FD P(9)= A4 01 80 80 7F 14 00 10 42
```

The extension (3) adds 37 B1, no other battery values, last B1 at line 72128. A long gap preceded first B1: prior decoded battery reply was 90 at line 35751. Exact onset cannot be inferred.

Repeat discharge: seven replies at lines 3251,3634,3647,3680,3692,3783,3895, respectively A0,B0,A0,A0,90,90,90. No B1 was decoded despite repeated warning. Long subsequent capture gap means this is not a disproof of the candidate flag, nor proof that bit 0 is the sole trigger.

Four-bar recovery: F0 at lines 5340,5342,5343 in initial file. Extension adds 283 F0; all 286 on channel 27, last at line 6870. Channel 27 also had 224 empty replies. Channels 12 and 42 had no decoded short replies in this capture; earlier channel 12 captures had many. Channel dependence may reflect sniffer configuration, capture timing, RF geometry or actual receiver behavior; do not assume telemetry is restricted to one hop. The recovery test correlates F0 and a full LCD, but does not isolate battery voltage from receiver power-cycle effects.

## Working telemetry format

| Bits | Mask | Proposed meaning |
|---|---|---|
| 7–4 | 0xF0 | Graded battery level, raw 0–15 encoding |
| 3–1 | 0x0E | Unknown, zero in audited one-byte replies |
| 0 | 0x01 | Candidate low-battery warning |

```cpp
uint8_t battery_level = status >> 4;
bool low_battery = (status & 0x01) != 0;
```

| Byte | Raw level | Candidate warning | Optional relative 0–255 scale |
|---|---:|---:|---:|
| F0 | 15 | 0 | 255 |
| E0 | 14 | 0 | 238 |
| D0 | 13 | 0 | 221 |
| C0 | 12 | 0 | 204 |
| B0 | 11 | 0 | 187 |
| B1 | 11 | 1 | 187 |
| A0 | 10 | 0 | 170 |
| 90 | 9 | 0 | 153 |

D0/E0 are historical observations, not in the audited files above. Scaling by 17 is a representation choice, not a voltage or capacity calibration. Only raw levels 9–15 have been reported; lower values are untested. F0 correlates with four bars, B1 with the three-bar warning session, but intermediate LCD thresholds remain unknown.

## Upstream correlation and related hardware

Pinned SGF22 implementation: https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/1056d13dadc679ee78ec46277ea32851b49d64fb/Multiprotocol/SGF22_nrf24l01.ino#L237-L244

Legacy SGF22 validates a three-byte enhanced reply using the first two bytes of payload as identity, with example 00 0B 00 -> 00 0B 01. It maps any nonzero third byte to zero in v_lipo1, otherwise 255; comment cites 2.9 V for 1S and 7.0 V for 2S. This is a binary synthetic battery status precedent, not a measured voltage sensor. F35 one-byte format appears to combine a graded level with a similar warning convention.

Related documented subtypes: SG F22 / FlyBear FX922 (F22), ParkTen F22S (F22S), KF700 J20 (J20), Cheerson CX-10 red PCB (CX10), FMS T28 (T28). See https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Protocols_Details.md#sgf22---97

FMS lists the F06 replacement transmitter for its 410 mm T-28 and 500 mm PA-18: https://www.fmshobby.com/products/f06-transmitter . Their manuals describe progressive aircraft battery warnings (T-28 manual https://device.report/manual/17392184 ; PA-18 manual https://device.report/m/ba7562f6269e8466db894558c91f83c6cf60e70429a067a9b5f5b8d14190acc0). These are research leads from the earlier investigation, not evidence of identical F35 hardware, byte encoding, interchangeability or alarm thresholds. PA-18 protocol remains unverified.

## Experimental implementation requirements

- Scope to F35 subtype only; preserve existing SGF22 behavior.
- Decode only valid one-byte enhanced replies for the configured flight address.
- Keep empty replies separate from valid battery measurements.
- Reuse existing telemetry infrastructure; examine binary A1 status for the warning and a separate suitable sensor for relative battery level. Do not silently publish synthetic values as physical volts or actual remaining capacity.
- Distinguish unknown/stale telemetry from healthy battery and preserve existing freshness semantics.
- Do not change RF timing, XN297 files, binding or control mapping. Avoid per-packet logging and unnecessary RAM/flash usage.
- Bench-test on responsive legacy-XN297 baseline; evaluate normal/low/stale/recovery cases before flight. Do not rely on the experimental warning as sole battery protection.

## Conclusion

Proceed with provisional bit decoding without further discharge. Evidence strongly supports graded aircraft battery information and a candidate independent alarm bit. Remaining uncertainties are exact voltage mapping, LCD thresholds, flag latching/hysteresis, whether the upper nibble also triggers stock warnings, and cross-model equivalence. No firmware changes are included in this documentation commit.
