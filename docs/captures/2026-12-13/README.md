# SAYZON F35 — 2026-12-13 guided stock-transmitter captures

Research only; no production firmware changes. Stock TX2 flight address 55 08 00 B1 FD. The original archive `F35_20261213_140724_906838_CH12.zip` and 29 extracted session files were added alongside this README in commit [`32ea50d`](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/commit/32ea50da7bad94c5695ef487d1674b9eeddd824b). The remote commit and 30-file addition were verified; the checksums below record the original supplied archive and files, not a fresh byte-for-byte verification of the remote copies.

Archive SHA-256: `e8db9dd75b3da288bc593b25d42b9fd432385bbcf96c8f86a66f9f6c11101d0f`. ZIP integrity check passed. Six directories, 29 files, 18,034,276 uncompressed bytes. Preserve the original ZIP, including raw dump, host arrival timing chunks, event annotations, metadata, and available summaries. The 134425 session has no summary.json. All labels say CH12 but the actual dump shows channels 27 or 12.

## Recount from original raw serial files

Counts below are matching-address enhanced packet lengths; bad CRC is a scanner-wide count. There is also one six-byte enhanced packet on the bind address and one other-address enhanced record in the 134425 session (not included in matching-address counts). No deduplication across separately recorded sessions is implied.

| Session (local time prefix) | Printed RF channel | 9-byte | 1-byte | Empty | Bad CRC |
|---|---:|---:|---:|---:|---:|
| 134425_386382 | 27 | 3922 | 7722 | 6685 | 719 |
| 140124_462374 | 27 | 1479 | 1367 | 1220 | 355 |
| 140724_906838 | 27 | 1962 | 0 | 0 | 167 |
| 170023_569263 | no valid packets | 0 | 0 | 0 | 1 |
| 170141_102142 | 12 | 4671 | 0 | 0 | 8 |
| 170512_262056 | 12 | 9820 | 0 | 0 | 8 |
| Total | | 21854 | 9089 | 7905 | 1258 |

Status: E0=9071, D0=13, 00=5. All lower bits are zero in these observations. The 00 responses are newly observed; their semantics are unknown, not proof of zero voltage or receiver fault. Different capture conditions and scanner limitations prevent attributing response counts to particular hopping channels with certainty. In particular counts are not ACK probabilities.

## New evidence and exact source locations

All line numbers are one-based in the corresponding capture.txt. Byte indices are zero-based.

- 170512_262056 lines 796–797: `B5 01 80 80 7F 10 00 10 42` -> `38 01 80 80 7F 10 20 10 42`. Offset 69991 inside annotated shoulder hold. Operator reports elevator rises and stays raised. B6 0x20 activates, B0 bit 7 clears; B5 remains manual-coded 0x10. Lines 2483–2484: `31 01 80 80 7F 10 20 10 42` -> `35 01 80 80 7F 10 00 10 42`, offset 218423 inside second shoulder hold. Operator reports exit. B0 bit 7 stays cleared. Supports persistent toggled auxiliary and session flag behavior already implemented in published V10; does not establish flight behavior.
- 170141_102142 event 05_shoulder press spans offsets 282715–368872; operator notes shoulder presses with aileron/elevator input. No independent rate/stunt flag found in manual-mode observations. No separately annotated before/after endpoints or LCD rate indication; missed brief packets and mode-dependent effects remain possible.
- New B5=04 occurs 415 times (339 in 134425, 76 in 140124). 134425 lines 6215–6217: `B8 01 81 80 7F 14 00 0F 42` -> `B0 01 81 80 7F 04 00 0F 42`. Apart from sequence, only B5 bit 4 changes. 140124 lines 3046–3049 and 3131–3132 also show bit 4 toggling. This supports separation of bits 2–3 from bit 4, not a semantic assignment to light, search, or rates. 08 remains unobserved in this set. Event labels nearest in offset are not proof of precise physical timing.
- 134425 lines 6234–6237: `A9 01 81 80 7F 04 00 0F 42` -> `95 01 80 80 7F 04 00 0F C2`. B8 bit 7 changes while lower 15 packed trim bits remain unchanged; one count rudder stick variation and sequence also change. Supports separate flag hypothesis. Operator separately observed long throttle trim toggles LCD bulb; aircraft light change not seen. Lighting is plausible but not synchronized/confirmed. 
- 170141_102142 line 2: channel 12, enhanced PID 1, scrambled, bind address C7 95 3C BB A5, six-byte payload `50 00 00 08 00 B1`. Compare October TX1 `51 00 00 08 00 92`. Repeated structure across two identities, direction/semantics unresolved. Do not add to binding implementation without validation.
- 140724_906838 annotated trims: B7 C4->C5 elevator up, C5->C4 down; B7 C4->A4 aileron left and back right; B8 31->35 rudder right and back 31. Provisional fields: E=B7&31; A=(B7>>5)|((B8&3)<<3); R=(B8>>2)&31. The actions labeled throttle trim also modify the upper trim field; mode/layout ambiguity means physical labels still need verification. Host timestamps are not RF timestamps.

## Next experiments

Short shoulder presses in each fixed X-Pilot position, individually marked, LCD L/H observation and actual servo travel; use same stick positions before/after. Mode 2 manual labels short press small/big angle and long press circling/exit; Mode 1 manual labels short press stunt. Do not assume independent dual rates exist. Isolate bulb and locator actions with exact physical button directions. Repeat channel-specific response capture under matched conditions. Keep EDF disconnected for bench tests. Preserve all raw bytes and timing.

## Original file integrity

SHA-256 per session file:
```
134425_386382/capture.txt a7a96d3144203c3deeb2b4dc4b0bf4cf6758fa8434ed7eedee8a5ebfc877b4bc
134425_386382/chunks.csv db46443618a35bc6c11f5b6beeb6026b181d9de4af5a6e0eeed463fd0e4fb531
134425_386382/events.jsonl fa7edc295819c9d8780020c164f5ff0af698714d016a7de13f83ad2e70af8808
134425_386382/metadata.json 84e29440a5d4c78c1458044c3633bf722d7ae2fd72da30d586492fcaf5f3ee45
140124_462374/capture.txt c1b972cce45f67fe0976979d42780a2d7fa899f2a600c4858969ea83203ca353
140124_462374/chunks.csv 6ade156a0bfe0b8053c1947219cc06e0033e684ace161be043465027a3709025
140124_462374/events.jsonl 3daa353ce5d16dfabb2f3ba44425a53f0ebd3297f8a946302b0ff11dc800375f
140124_462374/metadata.json 91fe93fe0c77fd585a2b485b9628c8c588ea71cc96025ebc32c4df71e40ad12b
140124_462374/summary.json a6ed5f6133a20f128e278ca1cd20e223ec4c54be5622bac94bb9c9d3c8dcda12
140724_906838/capture.txt b07ee78384d9cc0333e82941d13e08d3088d66f614bb7fff2976fed35ecc8ed3
140724_906838/chunks.csv f7bbb3a14adb7cf8ee888fade6ac5373e047893f5e79e21f9c6d44334cf35474
140724_906838/events.jsonl 27ef251077ad06d2161215c8ae549760f90eb3a87b1923c93ee81c227762f92b
140724_906838/metadata.json 1462bc68a5df178cc3395b17ef53b714f709cdc2454dac4f79617c636c8dbcef
140724_906838/summary.json 7f302a3a5ee6c0536fc22609829b19c8f2156b3970eb7dd765fe9fba342c187e
170023_569263/capture.txt 3709ebdb0ca06f92f16505daa32b01d9fc6d864d3dd5b105e036f62911e35e76
170023_569263/chunks.csv 1f35b7a331dbcec556f7b00ef0a7f00551d425686759030cfc2866d1a2653102
170023_569263/events.jsonl b88e297bb9c3ec5a7396f53717a36a402378a16410b54ab2b4b38418f20b9061
170023_569263/metadata.json dfcd4a5e4a52a01645446c41c14c1e236dfb3e2d7a44dcc64efc337cd8992cff
170023_569263/summary.json 4f53cda18c2baa0c0354bb5f9a3ecbe5ed12ab4d8e11ba873c2f11161202b945
170141_102142/capture.txt ec7153b159bd37a91f5639bf1301f13515ad0ec30f664a295373f4fb4e1e6524
170141_102142/chunks.csv e527d6778166126067623f40e58732f78212abbcc5d822adbfefdb85a4e1fa87
170141_102142/events.jsonl c4cc43fc7bab5bd4fceb115a2637b1cacc1260740ab921b6e1485ddd8855413e
170141_102142/metadata.json 699825c86314676046f92bf14d42cc0d8058c15f45686c3aa9ae76a9d64aa86b
170141_102142/summary.json ebcf138fbad4ca39eebdea9b83570fd529ff63a9388a5e410a22a35d44c40e05
170512_262056/capture.txt b54dd53b3da4b50de0db530978be1dd656f47daa875b6ad59e1df777be420e04
170512_262056/chunks.csv 45cd4b62bef0878434ee70bdffc8958fe9bec0bb037337bafefb23290d854e29
170512_262056/events.jsonl 92ce0d237e0ab0cb26f8ab5aafa894618ab135c66c872bd11e949de3989d5c4d
170512_262056/metadata.json e278b704e9628dea2eab1097a0e9528916d40c17e33bf68a54a9d81459982034
170512_262056/summary.json 5f484105da2dd8042b8ca587c256072c1d8dcfb62ad35317a34d4c5aa88b36cb
```
Full directory names are F35_20261213_<session>_CH12.
