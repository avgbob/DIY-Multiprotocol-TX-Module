# P51 compatibility experiment 1

**Bench candidate only. No successful bind, receiver acquisition, failsafe, motor safety or flight validation is claimed.** No aircraft or module was operated. The binary is local, outside Git. The experiment stages a fresh copy of V13 and adds protocol 97 SGF22 subtype 6 (P51). F35 stays subtype 5. The repository's production sketch is unchanged. Compiling the regular sketch alone does not include P51.

[Change manifest](MANIFEST.md) · [Recorded and projected handoff](handoff.csv) · [Host timeline](timeline.csv) · [Comparison and counterexamples](comparison.txt)

## Evidence boundary

The sibling RC-Protocol-Lab checkout must contain the following Git objects. No branch switches are needed.

* 63c8ff0a5a84cc9e3244033c80766387421e1546, hopdiag-ng/tests/fixtures/c1_hw_20261219/P51-R1-20261220-100101 and P51-R2-20261220-105630. Their SOURCE.md files and capture metadata describe the IRX4 recorder. Device microseconds are uncalibrated.
* dc56677c30e2347521e3fee79bf53c3c4a317fd1, research/DUET_P51_20261220, including original/P51_DIAGNOSTIC_FORENSIC_REPORT.md, P51_CLOSING_ADDENDUM.md, original/data/timelines and verification/REVIEW.md. compare.py uses the archived event index to locate each original recording and line, checks the line-file SHA-256, independently dewhitens, verifies CRC and compares time, channel, address, payload and PID for all 44,352 + 26,093 indexed P51 events. This is not an independent search for additional frames. The prior independent review also checked event completeness.
* TX source 0030585a9302fcad39c986c70af89b88bbd3eb58, Multiprotocol/SGF22_nrf24l01.ino, XN297_EMU.ino, Convert.ino and Multiprotocol.ino. The supplied kit's base 6a9cb5a7d3ac3492a857e80bd26a43d5c197c3c3 has an identical Multiprotocol tree. The kit's README and firmware/stock-handshake.json establish intent and image hashes. Static Thumb disassembly provides separate compiled evidence. See kit.txt. Its 22 entries contain no actual diagnostic firmware source or attempt trace. No remote source search is required.

## Reproduce

From tools/p51_experiment on Linux with Bash, GCC/G++, sanitizers, Git, tar and Python 3.12, run

    bash test.sh
    python3 kit.py /path/to/P51_V13_DIAGNOSTIC_KIT_20261220.zip /path/to/arm-none-eabi-objdump | diff -u kit.txt -

The first command builds temporary host executables, compares the recorded CSV and text outputs and exits nonzero on mismatch. Use --record only when intentionally refreshing the outputs. The second is a separate static provenance check requiring the supplied archive and both base commits. Append a directory of the eight loose files to kit.py to compare each to the kit. The scripts use no serial devices.

To build locally, use the board manager index in docs/Arduino_IDE_Boards.md. The following archives were verified against the SHA-256 entries in that index before extraction. Under an absolute ARDUINO_DATA directory, unpack each without its outer folder.

| Destination under packages/multi4in1 | SHA-256 |
|---|---|
| hardware/STM32F1/1.3.1 | 1b95420a2db6e780329e8090ce50fa1a1c36058d21f0492743d5d32908ffece3 |
| tools/xpack-arm-none-eabi-gcc/8.3.1-1.4 | 31338c3b8bdb32d9082a857f6d65a57c033e7d6eba1662a30c7fb3e83ff46597 |

    ARDUINO_DATA=/absolute/arduino-data bash build.sh /new/output/directory

Tests gate the build. It uses the repository's V13 STM32 MULTI_AIR AETR recipe, first reproducing V11 at 53c42b2f966a2da331934122c1468aa903e4e169 (SHA-256 c47958a66827f7354a88a8c58f958809302f42d0460d2cdb738d9bc67eafa14d). The local unvalidated candidate is 118,748 bytes, SHA-256 f29aeae998756d6f9051d343304b9c9b91c2b41269b697f101101287e16b7d26. Its subtype table contains F35 followed by P51. No release, flashing step or production integration is included.

## What is tested

The staged candidate and original V13 share the V13 host radio stubs. The candidate tests cover rejected, absent and repeated ACK conditions at the state boundary, TX timeout and restart, cancellation, reinitialization, no-bind startup, optional confirmation and missing confirmation, full control cycles, throttle endpoints and CH6 latch. The separate reader test compiles the staged enhanced reader with the captured empty ACK and 51 response, damaged CRC, wrong address and wrong width. RX time is modeled by callbacks. The stub does not simulate PLL lock, air scheduling, IRQ or the actual aircraft. PID in timeline.csv is a projection from the observed anchor using XN297_EMU lines 306–354. The host write stub records payloads before RF encoding.

All six existing subtypes had byte-identical host traces for 2,400 callbacks each with bind on and off. The original validation harness on staged code passed 16,777,216 hop inputs, 65,536 generated identities and 14 reinitializations. These comparisons do not establish cycle-exact hardware equivalence. The timing comparison uses scheduled slot starts, not measured emissions.
