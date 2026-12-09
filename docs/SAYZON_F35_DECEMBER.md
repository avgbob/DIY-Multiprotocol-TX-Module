# December 9 stock transmitter evidence

The two original pasted logs are in captures/2026-12-09. scan.txt is 193105 and bind.txt is 193248. Run `python3 tools/sayzon/december.py` from the repository root for SHA-256 values, counts, channel/sequence histograms, polynomial search and address predictions. Compare the [October audit](SAYZON_F35_ARCHIVE_AUDIT.md). Each December file ends with a truncated line.

| Stock TX | Flight address in dump display order | SGF22 row | Row channels (decimal) |
|---|---|---:|---|
| October | 55 08 00 92 14 | 4 | 24,55,39,71 |
| December | 55 08 00 B1 FD | 0 | 12,42,27,57 |

The December bind file contains three complete identical A0 09 0B 81 00 08 00 B1 packets, one empty bind-address packet and no complete A1. The flight file records 198, 94, 129 and 59 nine-byte packets at the four predicted channels respectively. Its opening C=12 pairs have approximately 3.97 ms spacing with intervening gaps near 27.85 ms. All 105 one-byte D0 and 92 empty flight-address records in the scan are at C=27.

## Address candidate

Compute CRC-8 over the first four displayed address bytes (55 B5 B6 B7), polynomial 07, initial register 00, MSB first, no reflection or final XOR. This gives both observed suffixes exactly. Two implementations (shift register and GF(2) polynomial division) agree across all 256 last bytes with the observed prefix. The standard check input 123456789 yields F4. The common A0 bytes 09 0B exclude both fixed 14 and their sum as general suffix rules. From the changed last byte alone, ordinary XOR with a constant and addition of a constant also fail.

Within the tested last-byte CRC differential family (odd polynomials, MSB first, displayed input/output bit order), only 07 transforms input XOR 23 into output XOR E9. Other bit-order conventions admit alternatives; the script prints them. Only B7 varied. Prefix dependence, initial state versus a fixed prefix, an ID lookup, and receiver acceptance of generated addresses are unresolved. Even an affine last-byte function F7*B7+36 modulo 256 fits both points. The clean CRC fit is a concrete leading hypothesis. Held-out predictions include D4 for 55 0D 00 92, 7F for 55 09 00 92, and 01 for 55 08 01 92. These supersede fixed-14 *predictions* in the older matrix.

## Source cross-check at 43bb1622ccfa5dc264939c9aecba85850338cb78

* Multiprotocol/SGF22_nrf24l01.ino, SGF22_initialize_txid: both IDs select the reported four-channel row. Neither exercises the overflow correction. Retain the exhaustive tools/sayzon/hop_rows.py result and 6E 92 discriminator (corrected row 0, uncorrected row 1).
* Multiprotocol/XK2_ccnrf.ino, XK2_initialize_txid: XK2/P10 uses an additive channel offset and constant CC address tail. Multiprotocol/Multiprotocol.ino forms a generic fifth byte by combining nibbles, which does not yield either observed suffix for the four displayed bytes. FrSkyR9_CRC8 in FrSkyR9_sx1276.ino uses polynomial 07 with initial FF for another purpose, so copying it as-is would give different outputs.
* Multiprotocol/XN297Dump_nrf24l01.ino, XN297Dump_process_packet: enhanced CRC checking and optional unscrambling precede address reversal for display. FD is a decoded address byte. The decoder separately checks the frame CRC. It can revise address length based on the packet control field.
* In the ordinary dump loop, the same channel variable is printed in decimal and written to NRF RF_CH on retune. The code resets RX and flushes its FIFO at a channel change. All 580 complete enhanced scan records following a recorded Channel= marker match its channel. Earlier records have no preceding marker. This rules out a decimal/hex mixup or mismatch to the latest printed marker in those records. It does not measure the carrier or identify the exact dump binary.
* Unexpected scan channels include 73 and 74 (13 and 15 nine-byte frames); these are far from the nearest predicted channel. Like predicted channels, they contain only low sequence residues 0,1,4,5. C=28 also occurs in the bind file with 27 flight-address frames. The captures establish off-row reception labels. They cannot resolve RF selectivity, images, or extra transmitted carriers. Scan order and dwell also limit count comparisons. Do not expand either hop table from these observations.

Firmware acceptance and general suffix generation remain open. This evidence supersedes the handoff's one-identity project status while preserving its October-specific findings.
