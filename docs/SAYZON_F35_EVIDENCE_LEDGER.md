# Evidence ledger — 2026-12-09
This supplement preserves exploratory findings without promoting them into verified protocol facts. Existing historical docs are not silently rewritten.
## Raw sources and known values
[Archive index](captures/README.md), [35-file original ZIP](https://github.com/user-attachments/files/33471553/SAYZON_F35_REDISCOVERED_XN297DUMP_LOGS_20261002-03.zip). Inventory reports 10,132,887 original bytes, 31 raw RX files, ~110,764 enhanced records, 35 originals total. Records not necessarily independent transmissions. Six files published as raw text.
Bind address C7 95 3C BB A5; channel 28; A0 A0 09 0B 81 00 08 00 92; A1 A1 00 00 00 00 08 00 92; candidate additional frame 51 00 00 08 00 92 in 030108 lines 575–604. Direction/meaning unknown. Flight address 55 08 00 92 14, hops 24/55/39/71, scrambled enhanced 1 Mbps, nominal 3970 us flight and 15910 us bind. One observed stock identity, not proof universal.
Nine-byte control candidate SEQ THR RUD ELE AIL MODE AUX TRIM TRIM. Byte5 10/14/18 observed in isolated mode sweep; mixed 00 also noted. Byte6 00/20 observed; 02/04 unsupported in prior complete recognizable flight audit. Byte7/8 vary in trim tests; full semantics not decoded. Sequence high bit and CH6 association require further analysis.
## Exploratory offline findings from prior conversation — reproduce before citing
Prior conversational analysis reported all 35 checksums matching, 96 one-byte responses: D0 43, E0 33, F0 20; all on C24 / known flight address. The original inventory only counted E0/F0. Reported by upload filename suffix:
| File time | D0 | E0 | F0 |
|---|---:|---:|---:|
|024638|1|0|0|
|025214|0|0|1|
|025351|35|0|0|
|032825|6|0|0|
|032949|1|0|0|
|144955|0|0|13|
|145444|0|0|2|
|150133|0|0|1|
|150643|0|0|2|
|152421|0|32|1|
|153710|0|1|0|
These are **prior reported results, not independently rerun for this commit**. In particular 025351 has 1041 enhanced records in old inventory and 32 empty packets; reconcile full counts with actual parser. No reproducible script/output currently supplied. Prior reports: C24 95892 controls/92 empty/96 status; 83/83 short gaps residual 400–600 us relative to 3977 us grid; 29 status→empty, 4 empty→status, 2 status→status near 3970 us, all PID increment mod4; 79 phase associations (64 first,15 second). Verify each with explicit filters, timing tolerances, CRC handling and ambiguity counts. Do not treat missing frames as evidence of absence or reconstruct wall-clock times by summing all printed intervals.
Directly checked published 152421 log has E0/F0/E0 at lines 370/670/720, same nearest neutral control values, and E0 with all mode values. F0 at 670 occurs 4465 us after preceding observed packet. These support response timing but do not identify transmitter direction. No synchronized voltage, alarm or RSSI measurements. D0/E0/F0 differ in bits 4/5, possible 2-bit field, independent flags or numeric levels. Battery condition is a hypothesis, not decoded; no assumed polarity, no calibrated voltage or RSSI.
## Capture limitations from source
[Original dump source](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/blob/sayzon-f35-beta-candidate/Multiprotocol/XN297Dump_nrf24l01.ino#L226-L282) reads payload, decodes/prints, toggles RX and flushes FIFO. May lose short-turnaround replies; actual loss unmeasured. Valid CRC records update time reference, bad CRC does not; avoid double counting. PCF variable named ack is printed when set; verify bit polarity against enhanced-mode spec before labeling. Fixed-channel passive captures do not prove direction or native ACK semantics.
## Cross-protocol leads
[SGF22 upstream](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/SGF22_nrf24l01.ino): 3-byte ID/status binary battery telemetry; XK2 similarly binary in [XK2 source](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/XK2_ccnrf.ino), hover 20 flag, but different encoding/PHY. [Protocol details](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Protocols_Details.md). [Panchip enhanced XN297 example](https://docs.panchip.com/pan1080dk-doc/1.0.2/docs-zdk/03_samples/proprietary_radio/sample_xn297.html) and [Chinese RF guide](https://docs.panchip.com/pan1070dk-doc/ndk-latest/04_dev_guides/ndk_prf_dev_guidance.html) are transport research leads, not a SAYZON application decoder. Related 76806/76102S manuals in prior notes are leads only; verify exact models and translations. [Latest test builds](https://downloads.multi-module.org/latest-test/) and [EdgeTX sniffer](https://sniffer.edgetx.workers.dev/) distinct projects; exact newer dump version user recalls not established. Audit changes before recommending.
## Community
[TJ report and videos](SAYZON_F35_COMMUNITY_VIDEO_LEADS.md): stock-equivalent main controls reported; CH5 manual/no gyro, 6G high, 6G low on his receiver; deliberate weight reversal; limited manual aileron on both TXs, +/-150% did not fix; CH6 hover, stunt unresolved; RSSI telemetry-lost alert disabled. Two receiver revisions reported not independently verified. [Community issue](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/issues/6).

## 2026-12-11 — Control byte 5 bit 4: observed toggle, function unresolved

Reprocessed the original October raw RX files (excluding scanner logs and embedded notes). Filter: complete enhanced RX records, scrambled Y, address 55 08 00 92 14, declared payload length 9 and exactly nine decoded bytes. Counts include repeats, not independent commands. Byte 5 counts: 10=25452, 14=3388, 18=69544, 00=1958; total 100342.

All 00 records occur in original `Pasted text(20261003-135525).txt` in the [35-file archive](https://github.com/user-attachments/files/33471553/SAYZON_F35_REDISCOVERED_XN297DUMP_LOGS_20261002-03.zip). Consecutive runs (hex byte, record count): (10,2224), (00,352), (10,184), (00,247), (10,574), (00,320), (10,281), (00,1039). At all seven transitions, ignoring the sequence byte, only byte 5 changes. Original line pairs: 2242/2243, 2601/2602, 2789/2791, 3039/3040, 3629/3630, 3951/3952, 4232/4233. Example:

```text
89 01 7F 80 7F 10 00 11 42
8C 01 7F 80 7F 00 00 11 42
```

Trim-candidate bytes also change during both states. Directional inputs remain near center during 00; no maximum-throw test exists in that state. Historical project discussion of trim-button operations is a contextual lead, not synchronized input evidence.

Hypothesis (NOT decoded): B5 & 0x0C selects normal flight state, B5 & 0x10 is an independent flag. Predicted combinations 04 and 08 were not observed. Do not label 00 a fourth flight mode. An accessory/light toggle or multifunction trim-button action is a leading hypothesis; a separate rate, gyro, calibration, or motor-enable function is not excluded.

Cross-protocol analogies, not evidence of identical F35 semantics:
- [SGF22](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/SGF22_nrf24l01.ino): shared mode/accessory byte; multifunction throttle trim operates light/video/photo; 0x10 denotes video.
- [XK2](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/XK2_ccnrf.ino#L81-L89): independent rate 01, hover 20, light 40, gyro-off 10, 3D 08, stunt 04; different layout/encoding.
- [FX](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/FX_nrf24l01.ino#L110-L156): A570 10 LED off; FX9630 dual 6G rates and 3D; Q560 10 lighting/trim-channel conflict, revised boards use 08; other subtypes pack mode, rate and trim selection.
- [V761](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/blob/master/Multiprotocol/V761_nrf24l01.ino#L102-L117): modes 08/0A/0C plus persistent calibration toggle 01.

[V10 control builder](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/blob/publish-sayzon-f35-v10-exp1/Multiprotocol/SGF22_nrf24l01.ino) always sets B5 bit 4, and the same 8-bit axis conversion is used in all modes. Increasing mixer weights cannot exceed the 8-bit endpoint. TJ previously reported the same manual throws with stock and beta and no improvement at +/-150%. No demonstrated way to expand maximum manual throw. Bench-only comparison of 10 vs 00, with EDF electrically disconnected and aircraft secured, should observe lighting, buzzer, servo center/throw, gyro compensation and motor-control signal separately. Do not change production firmware based on this hypothesis.

### Distinguish control bits from telemetry bits
Control B5 bits 3:2 vary in known normal mode codes; bit 1 is always zero in the above records (as is bit 0). Their individual semantics are unresolved. Separately, the one-byte receiver status decoder in V10 provisionally uses bits 7:4 as relative level and bit 0 as a low-battery warning; bits 3:1 (mask 0x0E) are explicitly unknown. The October raw-file reparse found 43 D0, 33 E0 and 20 F0 one-byte records for the known flight address; bits 3:1 and bit 0 are zero in all 96. This does not validate warning polarity or battery-level interpretation. Do not conflate the control B5 bit-4 toggle with telemetry status bits.
