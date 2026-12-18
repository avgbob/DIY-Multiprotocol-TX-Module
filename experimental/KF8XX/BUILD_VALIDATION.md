# KF8XX build validation

**Compilation and host simulation only.** No binary has been flashed. No hardware acceptance, no flight.

## Toolchain

| Item | Version | Source |
|---|---|---|
| arduino-cli | 0.32.2 (commit 2661f5d9), archive SHA-256 `325ae8c036518200a9810dcf2cd447d9cb946e7a9ce9b2691db59dfb50048807` | github.com/arduino/arduino-cli releases |
| Board package | multi4in1:STM32F1 1.3.1, archive SHA-256 `1b95420a2db6e780329e8090ce50fa1a1c36058d21f0492743d5d32908ffece3` | pascallanger/DIY-Multiprotocol-TX-Module-Boards |
| Compiler | xpack-arm-none-eabi-gcc 8.3.1-1.4, SHA-256 checked by arduino-cli against the board index | xpack-dev-tools releases |
| Board | `multi4in1:STM32F1:multistm32f103cb:debug_option=none` | Same as the upstream release build and the fork's pinned workflow |
| Configuration | `MULTI_AIR` on, `ENABLE_PPM` off, channel order AETR / TAER / RETA | Same recipe as upstream `mm-stm-serial-<order>-air` |
| Base | upstream master `a4c78ca12124577f30b6369b7509590bfd8e283b` | |

One deviation from the pinned set, local to the workspace these builds were made in: `downloads.arduino.cc` was not reachable, so the Arduino `ctags` 5.8-arduino11 helper was compiled from its source tag (github.com/arduino/ctags) with the identifier `__unused__` renamed for the current C library. `ctags` only generates function prototypes. `.github/workflows/kf8xx-experimental.yml` rebuilds on a GitHub runner with the stock helper and fails if the three hashes differ from `SHA256SUMS.txt`.

## Reproduce

```
experimental/KF8XX/build/build_irx4plus.sh <tree> <out dir> kf8xx-UNTESTED enabled
experimental/KF8XX/tests/run_tests.sh <out dir>
```

## Results

| Build | Order | Flash used (of 120,808) | RAM (data+bss) | SHA-256 of the .bin |
|---|---|---|---|---|
| Upstream `a4c78ca` | AETR | 119,320 | 4,696 | `94ca856e369a7b0fa11452a7b4845fa57fbcfcf0f88d805c64c264b703692834` |
| Upstream `a4c78ca` | TAER | 119,320 | 4,696 | `00330282baa2a0e7b967ac200ff7fd9c9eb6ab93e7b0c2f84027c9f3bb0cd034` |
| Upstream `a4c78ca` | RETA | 119,320 | 4,696 | `16a335028bd6839dbe21e1c6cb6a1eae1d742efbe40d2b7731a94e7e3a53454d` |
| Branch, KF8XX disabled | AETR / TAER / RETA | 119,320 | 4,696 | **identical to upstream, all three** |
| Branch, KF8XX enabled | AETR | 120,740 | 4,704 | `1fc7fc33a2351ed29b39705350a38947e402da8c98214dad3b04613f28918cd1` |
| Branch, KF8XX enabled | TAER | 120,756 | 4,704 | `eba91ff340cd167db1d325e026eb56b0a9a57c7a47f10242d81beb2b0910ba5b` |
| Branch, KF8XX enabled | RETA | 120,740 | 4,704 | `5312562b7de3e3bfe6ca328fab280764e7d0e2474aef9824040561475f0949fc` |

- **Reproducibility.** The enabled builds were made twice in different directories. The hashes are identical.
- **Cost of KF8XX.** 1,420 bytes of flash (1,436 with TAER), 8 bytes of RAM.
- **Near-full image.** A build of this size class (F35 Review 2, 120,660 bytes) lost protocol enumeration on the owner's IRX4 Plus on 10 December. The cause is not established. A reduced AETR build with 7,500 bytes free and two padded control builds are in `diagnostics/`, see `diagnostics/FLASH_FOOTPRINT_DIAGNOSTICS.md`.
- **Headroom.** 68 bytes of flash left (52 with TAER). Upstream alone is at 98.8%. Any upstream growth of more than that will stop this configuration from linking; the first draft of this protocol was 156 bytes too large and was reduced.

## Regression against the other protocols

| Check | Result |
|---|---|
| Binary with `KF8XX_NRF24L01_INO` commented out | Byte-identical to upstream for AETR, TAER and RETA. The edits to shared files change nothing when the protocol is off. |
| Symbols of the enabled build against upstream (1,003 symbols) | Every upstream symbol keeps its name, type and size except `multi_protocols`, the protocol table, which grows by one 19-byte entry. One compiler-generated switch table is renumbered at the same size. 7 symbols are added, all `KF8XX_*` / `kf8xx_*`. |
| Shared files touched | `Multiprotocol.h` (enum value 125, EEPROM offset 1783, comment), `Multi_Protos.ino` (name, table entry), `_Config.h` (enable line, comment), `Validate.h` (two exclusion lists), `Multi.txt`, `Protocols_Details.md`. No existing line of code is changed. |
| Not touched | SGF22, F35, XN297 emulation, XN297Dump, the nRF24L01 driver, releases, upstream master, PR #1231, PR #1235. |

| T18 5-in-1 air build (`multi5in1t18int`) | First push: failed, 880 bytes too large with KF8XX. Fixed by excluding KF8XX from `MULTI_5IN1_INTERNAL` builds in `Validate.h`. That build is now byte-identical to upstream (`311199f4…`, 120,264 bytes). The IRX4 Plus hashes did not change. |

Running other protocols on hardware is not part of this validation.

## Continuous integration on the fork

| Workflow | Commit | Result |
|---|---|---|
| `KF8XX experimental checks` (host tests, pinned build on a GitHub runner with the stock `ctags`, hash comparison) | `e823b7a` | Success: the three committed hashes were reproduced on the runner |
| Upstream `MULTI Test, Build, Deploy, Release` | `e823b7a` | 20 jobs passed, 2 failed: the T18 and T-Lite 5-in-1 release builds, for the size reason above |
| Both workflows | `ab875ef` (adds the 5-in-1 exclusion) | Both succeeded |

## Flash by symbol (AETR)

| Symbol | Bytes |
|---|---|
| `KF8XX_callback` (frame builders, receive check and link logic inlined) | 756 |
| `KF8XX_init` | 260 |
| `KF8XX_encode` | 120 |
| `KF8XX_finish_packet` | 96 |
| `KF8XX_send` | 48 |
| `KF8XX_interleave` | 46 |
| `KF8XX_outer_crc` | 40 |
| `KF8XX_whitening` | 30 |
| Protocol table entry and name | 25 |
| RAM: `kf8xx_flags`, `kf8xx_sched_first`, `kf8xx_sched_len` | 3 (8 after alignment) |

## Scheduler load

Not measured on a target. Estimate from the disassembly of the AETR build:

| Item | Estimate |
|---|---|
| Encoder | 17 instructions per input bit, 120 bits, plus per-byte work: about 2,500 instructions |
| Two CRCs | about 1,100 instructions |
| One operational frame, computation only | about 3,600 instructions: 50 to 150 µs at 72 MHz depending on the cycles per instruction assumed |
| SPI per period | about 45 bytes for the first copy, 31 for the second |
| Callbacks per 5,003 µs period | 2 (frame, then its second copy 1,316 µs later). Most protocols use 1 |
| Stack | Two 15-byte and one 30-byte local buffers at most |

## Host tests

`tests/run_tests.sh`, recorded in `results/`.

| Item | Result |
|---|---|
| `test_kf8xx`, channel order AETR | 16 tests, 5,415,636 checks, 0 failed |
| Same, TAER | 16 tests, 5,415,636 checks, 0 failed |
| Same, RETA | 16 tests, 5,415,636 checks, 0 failed |
| Mutation check | 24 of 24 single defects injected into the firmware source are detected |
| Bench helper self test | 464 frames |
| Static check | None of the 8 captured identities appears in the firmware source |
| Raw capture re-decode (needs RC-Protocol-Lab at `e442fa7`) | 448 of 448 distinct frames, same set and same captured blocks as the handoff |

What the tests are: the unmodified firmware sources (`KF8XX_nrf24l01.ino`, `NRF24l01_SPI.ino`, `Convert.ino`, headers) compiled for the host against a model of the nRF24L01 at the SPI level and a simulated aircraft. The aircraft model follows the INFERRED link sequence of the specification, so tests T09 to T12 show that the firmware is consistent with that model, not that a real aircraft accepts it.
