# Protocol enumeration with a near-full image: controlled diagnostic builds

**Status: built and analysed offline. None of these binaries has been flashed. The cause of the problem is not established.**

## The problem

Reported on the Q X7 with the IRX4 Plus: with a near-full firmware the module is recognised, but the radio's protocol list is no longer alphabetical and newly added protocols are missing. On 10 December the F35 Review 2 build (120,660 bytes) showed this, and a build without CFLIE and MJXQ reportedly did not.

A list that is not alphabetical and lacks new protocols is what a radio shows when it uses its own built-in list instead of the list the module exports. So the symptom says the export did not reach the radio or was rejected. It does not say why.

A smaller binary that works would not prove that size is the cause: leaving protocols out changes the size, the layout, the protocol count and the table contents all at once. The four builds below separate these.

## The four builds

Same compiler, board package, firmware version, recipe and channel order (AETR) for all. Rebuild with `build/build_diagnostics.sh <kf8xx tree> <upstream a4c78ca tree> <out>`.

| | Build | File | Sketch bytes | Free below the EEPROM area | Protocols | KF8XX | SHA-256 |
|---|---|---|---|---|---|---|---|
| A | Full KF8XX | `../binaries/kf8xx-UNTESTED-irx4plus-AETR.bin` (unchanged) | 120,740 | 68 | 82 | yes | `1fc7fc33…8cd1` |
| B | KF8XX without CFLIE, MJXQ, WK2x01 and BUGS | `binaries/kf8xx-UNTESTED-irx4plus-AETR-reduced.bin` | 113,308 | 7,500 | 78 | yes | `63e43628…bd51` |
| C | B plus 7,392 bytes of inert padding | `binaries/DIAGNOSTIC-C-kf8xx-reduced-padded-AETR.bin` | 120,740 | 68 | 78 | yes | `0eaed2d9…c754` |
| D | Upstream `a4c78ca`, no source change, plus 1,364 bytes of inert padding | `binaries/DIAGNOSTIC-D-upstream-padded-AETR.bin` | 120,740 | 68 | 81 | no | `268344fb…41db` |

- B is the binary for bench testing. It keeps KF8XX, protocol number 125, telemetry, the protocol-list export and every KF8XX constant: the only difference from A's configuration is four commented-out protocol lines.
- B and C export the same protocol table, entry for entry. C differs from B only by the padding.
- A, C and D have the same file size (120,764 bytes) and end at the same address.
- All four carry the same 24-byte signature, `multi-x00000b81-01030477`. A flashing tool that checks the signature cannot tell them apart.

### Padding

| Item | Detail |
|---|---|
| What | A constant byte array, never executed. Pattern `(i × 7 + 3) mod 256`, so a read-back can be checked against it and it is never a run of `FF` or `00` |
| Where | Its own input section `.text.diag_pad`, which the linker script puts inside `.text`. C: `0x08019514`..`0x0801B1F3`. D: `0x0801A8A8`..`0x0801ADF7` |
| Why there | Everything after `.text` (the `.data` load image, then `.rodata` with the protocol table) moves up by the padding size, as it does when real code is added. The final pages of C and D therefore hold the same kind of content as in A |
| How it is kept | A static constructor reads one byte through a volatile pointer. Without that reference `--gc-sections` removes the array (first attempt: the build grew by 24 bytes only) |
| D only | 4 more bytes in `.rodata`. The image grows in 16-byte steps with `.text` padding and D needed a remainder of 12 |
| Source | `build/make_pad.py`. The generated files are `padding-C.ino.txt` and `padding-D.ino.txt` |
| Side effect | The constructor and its table entry add about 30 bytes of code that runs once before `setup()` |

## What the layout comparison shows

Full tables per build: `LAYOUT_TABLES.md`.

| Fact | A | B | C | D | Upstream unpadded | Review 2 (10 Dec, failed on hardware) |
|---|---|---|---|---|---|---|
| Image ends at | `0x0801F7BB` | `0x0801DAB3` | `0x0801F7BB` | `0x0801F7BB` | `0x0801F22F` | `0x0801F76B` |
| Protocol table `multi_protocols` | `0x0801EE81`..`F4A9` | `0x0801D1C5`..`D7A1` | `0x0801EECD`..`F4A9` | `0x0801EE93`..`F4A8` | `0x0801E907`..`EF1C` | `0x0801EE33`..`F45B` |
| Table reaches into pages `0x0801F000` and `0x0801F400` | yes | no | yes | yes | no | yes |
| Last 1 KB page of the image | `0x0801F400` | `0x0801D800` | `0x0801F400` | `0x0801F400` | `0x0801F000` | `0x0801F400` |

1. **Section order.** The image is `.text`, then the `.data` load image, then `.rodata`. The protocol table and the protocol name strings are in `.rodata`, so they are always near the end of the image. In a near-full image they sit in the last two or three flash pages.
2. **The failing Review 2 binary and builds A, C, D share one layout property**: the protocol table occupies the whole page `0x0801F000` and continues into `0x0801F400`, the last page below the EEPROM area. In B and in the unpadded upstream build it lies entirely below `0x0801F000`.
3. **The last words of the image** are libmaple's start-up record (`_lm_rom_img_cfgp`, at `0x0801F7A0` in A). The board's pin map is also in the last page. If the whole last page were wrong the module would not start at all, which is not what was reported.
4. **Binary against ELF.** Each `.bin` is exactly `objcopy -O binary` of its ELF plus the 24-byte signature. Nothing else is added by the build.
5. **The firmware's own flash writes.** The only flash-writing code linked in is the EEPROM emulation, built with base `0x0801F800` and 1 KB pages (the constant is in the constructor's literal pool). As built, it does not write below `0x0801F800`. This was checked in the binary, not on a module.
6. **Recipe.** `build_irx4plus.sh` applies the same three changes as the upstream release script for `mm-stm-serial-aetr-air`: `MULTI_AIR` on, `ENABLE_PPM` off, channel order. With KF8XX disabled the result is byte-identical to the upstream source built the same way.
7. **Table order.** The table in the firmware is in upstream's source order, which is close to alphabetical but not strictly so in any build. A strictly alphabetical or a number-ordered list on the radio is the radio's doing.

Point 2 is a correlation over one failing binary. It is a reason to look at those pages first, not a finding.

## Hypotheses and what each predicts

"Works" means the radio shows the module's own list, with KF8XX where the build has it.

| | Hypothesis | A | B | C | D |
|---|---|---|---|---|---|
| H1 | **Image extent or layout.** Something goes wrong when the image, or the protocol table, reaches the last pages: the flashing tool or bootloader mishandles them, or something overwrites them afterwards | fails | works | fails | fails |
| H2 | **Protocol count or table size.** The radio or the export gives up beyond some number of protocols | fails | works | works | works if 81 is under the limit |
| H3 | **KF8XX itself.** Its table entry, number 125, option type or name upsets the export or the radio | fails | fails | fails | works |
| H4 | **Flashing is unreliable regardless of content** | no pattern, changes between attempts with the same file | | | |
| H5 | **Radio side only.** Radio firmware, cached list, module settings | no dependence on the build at all | | | |
| H6 | **Build tooling.** The locally built helper or another tool difference produces a bad image | ruled out for A offline: a GitHub runner with the stock tools reproduced the same hashes. B, C, D were built with the same local tools and not yet rebuilt elsewhere | | | |

Reading the outcome:

| Result | Supports | Does not support |
|---|---|---|
| B works, A, C and D fail | H1 | H2, H3 |
| B and C work, A fails, D works | H2 or H3 cannot be told apart yet. Leave one more protocol out of A, or add one dummy entry to B, to separate them | H1 |
| B, C work, A and D fail | Count limit between 78 and 81 (H2) | H1, H3 |
| Only D works | H3 | H1, H2 |
| All four work | The December failure does not reproduce with these builds. Suspect H4 or H5, or something specific to the F35 builds | H1, H2, H3 as stated |
| All four fail | H5, or the flashing method (H4) | Anything build-specific |
| A result changes when the same file is flashed again | H4 | |

H1 covers several different mechanisms (tool, bootloader, later overwrite). The four builds cannot separate those. The read-back can.

## Read-back: does the written flash match the binary?

This is the direct test and it should be done whatever the four builds show.

1. Flash a build with the usual method. Check the radio. Note the result.
2. Read the flash back with a tool that does not go through the same write path, for example an ST-Link, or the ROM serial bootloader with `stm32flash -r`, or `dfu-util -U` if the USB bootloader allows uploads. Read the whole chip (128 KB from `0x08000000`) if possible.
3. `python3 diagnostics/compare_readback.py <flashed .bin> <read-back>` (add `--readback-base 0x08002000` for an application-only read-back). It reports every 1 KB page that differs, whether the read-back there is erased, and the EEPROM page status words.
4. Do it once straight after flashing and once after the module has been used with the radio (model selected, a bind done). A page that is right after flashing and wrong after use was overwritten by the running firmware or the bootloader, not by the flashing tool.

| Read-back result | Meaning |
|---|---|
| Identical, radio list still wrong | The flash is not the problem. H2, H3 or H5 |
| Pages at the end erased or stale straight after flashing | The flashing tool or bootloader did not write them. H1, tool variant |
| Identical after flashing, different after use | Something writes there at run time. H1, overwrite variant. The EEPROM status words tell whether the emulation is where the build says it is |
| Differences elsewhere, or changing between attempts | H4 |

## Controls

| Control | Reason |
|---|---|
| Same flashing method, cable, radio firmware and module for all runs | Requested, and H4/H5 otherwise confound everything |
| Order A, B, C, D, then A again | Shows drift and whether a result repeats |
| Do not erase the EEPROM area between runs | The emulation's state should be the same for all four |
| Power-cycle the module and re-enter the model setup page each time | Radios cache the protocol list |
| Record radio firmware name and version, flashing tool and version, and the module's reported version | Needed to interpret H5 |
| Aircraft off, no bind, throttle low | Protocol enumeration needs no RF link. These are still unflashed, untested KF8XX builds: the gates of `../BENCH_TEST_PLAN.md` apply, and D contains no KF8XX at all |

## Not done

- No binary was flashed, so no hypothesis has been tested.
- B, C and D were not rebuilt on a second machine.
- The radio's side of the protocol-list exchange was not examined. Which radio firmware is in use is not recorded here.
- Intermediate footprints were not built. `make_pad.py` takes any size, so a threshold search between 113 KB and 120 KB is a matter of running it.
