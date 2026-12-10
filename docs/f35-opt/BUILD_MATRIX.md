# Optimized release checks

| Target | Order | Optimized flash | Static RAM | Bytes free (negative = overflow) |
|---|---|---:|---:|---:|
| standard | AETR | 120676 | 4704 | 132 |
| standard | TAER | 120692 | 4704 | 116 |
| standard | RETA | 120676 | 4704 | 132 |
| five | AETR | 120676 | 4664 | 132 |
| five | TAER | 120692 | 4664 | 116 |
| five | RETA | 120676 | 4664 | 132 |
| t18 | AETR | 121624 | 4656 | -816 |
| t18 | TAER | 121640 | 4656 | -832 |
| t18 | RETA | 121624 | 4656 | -816 |
| tlite | AETR | 121688 | 4656 | -880 |
| tlite | TAER | 121704 | 4656 | -896 |
| tlite | RETA | 121688 | 4656 | -880 |

Executed the upstream firmware release recipes in separate clean checkouts of the optimized tree. Counts below use CLI size reports and process exit status. Excess-size binaries may still be generated.

| Release recipe | Builds reporting size | Exit status |
|---|---:|---:|
| 4in1_native_debug | 1 | 0 |
| 4in1_no_debug | 12 | 0 |
| 4in1_serial_debug | 1 | 0 |
| 5in1 | 9 | 0 |
| avr_noboot | 3 | 0 |
| avr_optiboot | 3 | 0 |
| cc2500_128k | 6 | 0 |
| cc2500_64k | 6 | 0 |
| orx | 2 | 0 |
| t18int | 9 | 3 |
| tlite | 9 | 3 |

The non-firmware scripts packaging job and the separate CI per-protocol stress jobs are outside the release image counts. The GitHub Actions API returned zero push runs for the optimized commit at verification. The measurements above are local.
