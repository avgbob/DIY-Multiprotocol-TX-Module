# UNTESTED experimental binaries

**These files have never been flashed to a module and have never transmitted.** They exist so that the build can be reproduced and checked by hash. Do not flash them without going through `../BENCH_TEST_PLAN.md`, propellers removed.

| File | Target | Radio channel order |
|---|---|---|
| `kf8xx-UNTESTED-irx4plus-AETR.bin` | STM32F103CB 4-in-1 module (iRangeX IRX4 Plus), serial input, air protocol set | AETR |
| `kf8xx-UNTESTED-irx4plus-TAER.bin` | same | TAER |
| `kf8xx-UNTESTED-irx4plus-RETA.bin` | same | RETA |

Built from upstream `a4c78ca` plus this branch with `../build/build_irx4plus.sh`. Hashes are in `../SHA256SUMS.txt`, sizes and the toolchain in `../BUILD_VALIDATION.md`.
