# October archive audit

Reproduce with Python 3 from repository root. Use a new CSV filename on each run.

```sh
python3 tools/sayzon/audit.py SAYZON_F35_REDISCOVERED_XN297DUMP_LOGS_20261002-03.zip records.csv
python3 tools/sayzon/hop_rows.py
```

[Archive and project context](SAYZON_F35_AGENT_HANDOFF.md). Parser revision 1af35c07bcd7c6ba5b38ff1bc94d70aea4f2c9ed. All 35 original members passed their manifest checks. Packet counts include repeats across the 31 raw RX uploads. Source-file boundaries and line numbers are retained. Bad CRC entries have no decoded payload. Flags are printed tokens. Two incomplete lines are preserved as unparsed: 032019 line 3814 and 150643 line 5358. The latter starts with an enhanced header, explaining the one-record difference from the lexical inventory.

Only one complete enhanced bind identity appears. Both the constant 14 and the candidate sum 09+0B predict its suffix. C=28 carries 4451 complete flight-address records despite 28 being absent from the proposed SGF22 row. Channel here means the dump's printed setting. This discrepancy warrants checking scanner configuration and channel conventions before interpreting hop frequencies. One-byte values have no established application meaning.

## Exact parser output

```text
classification {'bad-crc': 617, 'enhanced': 110763, 'standard': 1084, 'unparsed': 2}
enhanced | 24 | 55 08 00 92 14 | 0 |  | 92
enhanced | 24 | 55 08 00 92 14 | 1 | D0 | 43
enhanced | 24 | 55 08 00 92 14 | 1 | E0 | 33
enhanced | 24 | 55 08 00 92 14 | 1 | F0 | 20
enhanced | 24 | 55 08 00 92 14 | 9 | * | 95891
enhanced | 28 | 55 08 00 92 14 | 9 | * | 4451
enhanced | 28 | C7 95 3C BB A5 | 0 |  | 3
enhanced | 28 | C7 95 3C BB A5 | 6 | 51 00 00 08 00 92 | 1
enhanced | 28 | C7 95 3C BB A5 | 8 | A0 09 0B 81 00 08 00 92 | 10165
enhanced | 28 | C7 95 3C BB A5 | 8 | A1 00 00 00 00 08 00 92 | 64
standard | 24 | 55 08 00 92 14 | 13 | * | 1
standard | 24 | 55 08 00 92 14 | 15 | * | 1
standard | 24 | 55 08 00 92 14 | 17 | * | 2
standard | 24 | 55 08 00 92 14 | 18 | * | 4
standard | 24 | 55 08 00 92 14 | 19 | * | 2
standard | 24 | 55 08 00 92 14 | 20 | * | 2
standard | 24 | 55 08 00 92 14 | 21 | * | 1
standard | 24 | 55 08 00 92 14 | 22 | * | 3
standard | 24 | 55 08 00 92 14 | 23 | * | 5
standard | 24 | 55 08 00 92 14 | 24 | * | 3
standard | 24 | 55 08 00 92 14 | 25 | * | 1
standard | 24 | D0 E2 4B 23 F7 | 15 | * | 4
standard | 24 | D0 E2 4B 23 F7 | 16 | * | 5
standard | 24 | D0 E2 4B 23 F7 | 18 | * | 1
standard | 24 | D0 E2 4B 23 F7 | 19 | * | 7
standard | 24 | D0 E2 4B 23 F7 | 20 | * | 3
standard | 24 | D0 E2 4B 23 F7 | 21 | * | 3
standard | 24 | D0 E2 4B 23 F7 | 22 | * | 2
standard | 24 | D0 E2 4B 23 F7 | 23 | * | 1
standard | 24 | D0 E2 4B 23 F7 | 25 | * | 2
standard | 24 | D0 E2 4B 23 F7 | 8 | * | 1021
standard | 28 | 42 7F 77 0A 46 | 16 | * | 2
standard | 28 | 42 7F 77 0A 46 | 21 | * | 1
standard | 28 | 55 08 00 92 14 | 20 | * | 1
standard | 28 | C7 95 3C BB A5 | 16 | * | 2
standard | 28 | C7 95 3C BB A5 | 23 | * | 1
standard | 28 | D0 E2 4B 23 F7 | 8 | * | 3
```

## Candidate hop generator

Source SGF22_initialize_txid in driver blob b447e77c2ebc65b8df5269a5f2c69252dbf86ef7. Exhaustive host enumeration covers both byte orders. Adjacent 6D/6E vectors cross the carry threshold with B7 fixed. Receiver acceptance of alternative identities, addresses and rows remains unverified.

```text
row populations [(0, 13312), (1, 13056), (2, 13056), (3, 13056), (4, 13056)]
byte-order discriminators 0
overflow-correction discriminators 32640
08 92: corrected 4, uncorrected 4
0D 92: corrected 4, uncorrected 4
09 92: corrected 0, uncorrected 0
6D 92: corrected 0, uncorrected 0
6E 92: corrected 0, uncorrected 1
```
