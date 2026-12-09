# SAYZON F-35 — community video evidence (TJ.RC.UK)

**Creator credit:** **TJ.RC.UK**, as identified by the project author. Thanks to the creator for documenting the aircraft and experimental firmware.

| Video | Evidence summary |
| --- | --- |
| [Maiden flight: stock TX + RadioMaster Zorro / F35v7 beta](https://www.youtube.com/watch?v=fL6LxbjGRUI) | ~21:50 video presents a stock-transmitter flight followed by an F35v7 MultiProtocol flight segment using a RadioMaster Zorro. Around **5:30 (stock TX)** and **13:30 (beta segment)**, the pilot describes sluggish manual-mode roll / limited throw. Because the concern appears in **both** segments, it cannot yet be attributed to the custom protocol. |
| [Unboxing and initial MultiProtocol testing](https://www.youtube.com/watch?v=RpbA2R1GyM8) | ~8:00 video shows stock transmitter and RadioMaster Zorro. Around **7:00**, onscreen captions describe the stock three-position switch: **manual/no gyro**, **partial gyro**, and **6G self-leveling**. These are the creator's descriptions, not a confirmed mapping of our CH5 values. |

**Evidence basis:** User-provided copies were reviewed through sampled video frames and captions; audio and every frame were not exhaustively verified. The creator's video presentation is valuable independent field-test evidence, **not yet a verified RF/firmware provenance or safety validation**.

## Historical follow-up questions (before December 9 reply)
1. Was the second flight **actually controlled by F35v7 MultiProtocol**, and which exact binary and RF module did the Zorro use?
2. Does the **three-position flight-mode switch** behave identically with stock and F35v7 (manual / partial gyro / 6G), including throws and gyro response?
3. Were binding, auxiliary controls, reconnection or telemetry different? Please share setup details, timestamps, clips, PCB photos or original RF captures if available.

**Community reports:** [Issue #6](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/issues/6) · **Upstream discussion:** [Pascal's issue #1196](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196) · **v8 beta release:** [f35v8.bin](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/releases/tag/sayzon-f35-v8-exp.1)

## Independent field report — TJ.RC.UK, 2026-12-09

**Source:** [TJ.RC.UK's RCGroups thread](https://www.rcgroups.com/forums/showthread.php?4975063-Sayzon-F35-RTF-2-3s-Brushless-EDF-First-Look-Radiomaster-Zorro-Flight-Beta-F35v7), firsthand reply supplied by the project author on December 9, 2026. This is independent pilot-reported flight and stock-versus-beta comparison evidence, not an instrumented RF test. The exact reply permalink and firmware file/hash have not been independently verified.

| Item | Reported observation |
| --- | --- |
| Radio/module | RadioMaster Zorro internal 4-in-1; AETR; EdgeTX 2.8.4-RM-Build; reported MULTI display "V1.3.4.74 Bind". Exact flashed binary/build and hash outstanding; video identifies v7 beta, not v8. |
| Primary controls | Flight performance and response essentially identical to stock in all three modes, except CH6 stunt/hover functionality. |
| CH5 toward pilot | Full manual, no gyro. |
| CH5 middle | 6G high rates; returns to level when sticks released. Earlier AS3X/wind-buffeting description was the pilot's expectation before flying, explicitly corrected by firsthand flight observations. |
| CH5 away | 6G low rates, full self-leveling; up-elevator deflection increases slightly in this mode with both stock and beta. |
| CH5 reversal | Pilot intentionally reversed channel weight on Zorro to match preferred switch orientation; not evidence of a protocol axis reversal defect. |
| Manual aileron throw | Identical deflection with stock and beta; extended +/-150% on Zorro made no difference. More deflection in 6G modes; automatic stunt roll works on stock, loops reported less satisfactory. Receiver-side limitation is a plausible interpretation, not a proven internal mechanism. Do not change scaling solely to compensate. |
| CH6 | Two-position, three-position (furthest-away position), and momentary switch all activate hover. Automatic stunt command has not been demonstrated with beta. Exact stock button sequence and hover exit behavior remain open. |
| Telemetry | Repeated RSSI telemetry-lost voice alert; pilot disabled alert. Valid RSSI values, battery telemetry and actual RF link-loss behavior not established. |
| Receiver versions | Pilot reports two flight-controller versions, with his newer dual-rate 6G version lacking an AS3X-equivalent mode. Other revision behavior, PCB identity and firmware differences not independently verified. |

**Interpretation:** This strengthens evidence for interoperability on a different module platform (internal Zorro 4-in-1 versus original external IRX4 Plus) and independent reported flight operation of the experimental beta. It does not establish exact binary provenance, universal compatibility, native ACK timing, receiver identity derivation, failsafe, or v8 flight validation. The CH5 physical switch positions are not a direct measurement of the on-air values 0x10/0x14/0x18. Avoid assigning universal stabilization labels to those bytes across receiver revisions. CH6 hover is now a reported user-facing result; do not equate it with a decoded stunt flag or assume byte 6/sequence-bit causality without isolated stock captures.

**Next evidence:** confirm binary filename/hash; obtain receiver PCB markings for both reported versions and a second stock TX identity capture; document stock stunt/hover button sequence, short/long press and stick interaction, and CH6 release behavior; capture isolated commands and compare packet fields; check actual RSSI/battery readings. Conduct bench experiments with EDF electrically disconnected and aircraft secured; do not deliberately test RF loss in flight.

**Safety:** v8 remains experimental and not flight-validated by this project; begin additional firmware tests with the motor/EDF electrically disconnected. Video links credit the creator; footage is not rehosted here.
