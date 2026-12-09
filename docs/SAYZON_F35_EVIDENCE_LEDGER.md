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
