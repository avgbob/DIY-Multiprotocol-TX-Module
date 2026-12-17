# SAYZON F-35 V13 Experimental

Branch `sayzon-f35-v13-experimental`, based on V11 `7c1116f9`. It has two commits:

1. `6a9cb5a7` **firmware**: `Multiprotocol/SGF22_nrf24l01.ino` and two lines in `Protocols_Details.md`. This commit stands alone and is the only part intended for eventual upstream submission.
2. **tools and docs** (experimental branch only, not for upstream):
   - `tools/f35_v13_build/`: reproducible build;
   - `tools/f35_v13_validation/`: host validation;
   - this folder.

| File | Content |
|---|---|
| `RELEASE_NOTES_V13.md` | what changed, what did not, evidence status, binaries |
| `BENCH_VALIDATION_PLAN_V13.md` | eight bench tests (prepared, not run) and two decisions needed |
| `V13_SOURCE_DIFF_vs_V11.patch` | `git diff 7c1116f9 6a9cb5a7` |
| `results/VALIDATION_RESULTS.txt` | host validation run: 2^24 identities, 65,536 generator identities, re-init, table, V11/V13 streams |
| `results/IDENTITY_TABLE_VALIDATION.md` | required identity tables, measured vs predicted |
| `results/v11_v13_stream_comparison.tsv` | 360 simulated runs (6 sub-protocols × 30 identities × bind / bound) |
| `results/SHA256SUMS.txt`, `BUILD_PROVENANCE.txt`, `build_log.txt` | binaries and how they were built |
| `results/FUNCTION_DIFF_V11_V13.txt` | V11 vs V13 compiled code |

In the function diff, only `SGF22_init()` changes. The vector table entries differ only because code placed after `SGF22_init()` moved by 52 bytes.

## Reproduce from a fresh clone

```bash
git clone -b sayzon-f35-v13-experimental https://github.com/avgbob/DIY-Multiprotocol-TX-Module && cd DIY-Multiprotocol-TX-Module
bash tools/f35_v13_validation/run_validation.sh /tmp/v13_val      # g++ and python3; about 10 s
bash tools/f35_v13_build/build_v13.sh /tmp/v13_bin 6a9cb5a7         # board package multi4in1:STM32F1 1.3.1 and xpack gcc 8.3.1-1.4 in ~/.arduino15
```

`build_v13.sh` stops unless rebuilding V11 reproduces all three released V11 binaries byte for byte.
