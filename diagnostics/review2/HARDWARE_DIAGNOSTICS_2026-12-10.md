# F35 Review 2 — hardware diagnostic observations (2026-12-10)

## Scope
Operator-reported bench observations on FrSky Q X7 with external iRangeX IRX4 Plus STM32 4-in-1, AETR AIR. These are not instrumented latency measurements or flight validation. Review 2 firmware source is 3538f18c9a0719b84e1b636ce8c249c7f86520ca (driver changes through 55cdab9). Pascal's review: https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7582108345.

## Comparison
| Build | Flash bytes / 120808 | Free bytes | Reported module protocol discovery | Reported responsiveness |
|---|---:|---:|---|---|
| BETAF35, 1.3.4.74, research candidate cac628697a4935f563d587900c8ae41d4c31b6e6 | 117520 | 3288 | Normal | Reference |
| Unmodified upstream 1.3.4.77, 1056d13dadc679ee78ec46277ea32851b49d64fb | 119776 | 1032 | Normal | Not applicable to F35 |
| Clean F35 candidate fc2e2c9db11d9bf6c745455d4f355633fcf9a7af | 120804 | 4 | Nonalphabetical fallback list / discovery failure | Not assessed in this comparison |
| Review 2 original | 120660 | 148 | Nonalphabetical list, no module telemetry | Not assessed |
| Review 2 headroom, current XN297 | 117500 | 3308 | Restored | Very sluggish vs BETAF35 |
| Review 2 headroom, legacy XN297 | 118104 | 2704 | Reported working | Operator reports as responsive as BETAF35 |

The compiled original Review 2 binary contains the SGF22 registration (97), six subtypes including F35 (5), and corresponding table pointers. No evidence that the protocol was omitted from that binary.

## Reproduction and provenance
All diagnostic builds use Arduino CLI 0.32.2, multi4in1:STM32F1 core 1.3.1, board multistm32f103cb:debug_option=none, AETR, MULTI_AIR, ENABLE_PPM undefined. Headroom builds additionally undefine CFLIE_NRF24L01_INO and MJXQ_CCNRF_INO through _MyConfig.h. Exclusions are diagnostic only, not a permanent decision for standard release builds.

- Upstream diagnostic: workflow commit a2634bbdec38765c01238d67604f068ef082d84b, run https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48565868755, artifact 16415675475.
- Review 2 headroom: workflow commit 13f25836f178e1497196885d1539bb971a3ae780, run https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48567698800, artifact 16416561003, RAM 4656 bytes, binary SHA-256 73896ffba85d45bdaa2ece7944cdca21e1a2e413a4582102452980c409b544f7.
- Review 2 legacy XN297: workflow commit dbf6b473e88419912a3e0fd81c91a48592d87314, run https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48570502090, artifact https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48570502090/artifacts/16416489781, RAM 4648 bytes, F35_REVIEW2_LEGACY_XN297_AETR.bin SHA-256 9e3faf3ab7a1e8c99ef9a573ba542833ad3706337e0914250aa36124e02f6ef5 (from CI log). The workflow restores XN297_EMU.ino, iface_xn297.h and XN297Dump_nrf24l01.ino from cac628697a4935f563d587900c8ae41d4c31b6e6; F35 driver remains Review 2. Artifact includes patch and provenance. This is a temporary diagnostic hybrid, not an upstream-ready release.

## Interpretation and limits
1. Protocol discovery failure correlates with the larger F35 builds on this hardware. Unmodified .77 works, and disabling two protocols restores discovery. This does not prove a flash capacity threshold, bootloader defect or memory-layout root cause; exclusions change code/data layout and RAM as well as size. Isolate individual exclusions and inspect flash/bootloader/serial behavior before generalizing.
2. Restoring the three matched legacy XN297 files while holding Review 2 and its exclusions fixed restores subjective responsiveness. This implicates the XN297 revision set or its interaction with F35; it does not establish the particular commit, CRC error, packet loss or timing mechanism. Nominal F35 callback schedule is unchanged between research candidate and Review 2: 3970 us flight period, 125 us initial poll, 25 us subsequent polls, 600 us timeout, 700 us receive window. Mock traces do not test physical RF timing. Candidate upstream commits for isolation: d3293afdab85bf3e3fab82a38d9694748dd7de37, 91199e146e70a05cfc536ca3331d9627da473215, b2507527d6e45c7c3032878834c57fba617139bf. Compare actual encoded packets and measure RF timing/delivery before choosing an upstream-compatible fix.
3. No calibrated battery telemetry interpretation, range, motor failsafe or flight reliability has been established.

## Hardware checkpoint on responsive hybrid
Disconnect EDF, confirm SGF22/F35 and AETR, disable autobind, record receiver number and power sequence. Explicit bind once, verify control and all three CH5 modes, test both endpoints of each axis (including recovery from minimum; throttle output unobserved unless measured), receiver-only power cycle with TX left on and no Bind, TX-only restart with receiver left on and no Bind, both off/on without Bind, wrong receiver number isolation and recovery on original identity without Bind, explicit bind to second identity and reciprocal isolation, early bind termination on paired identity, RF loss/recovery and surface behavior. Record failures before rebinding. Low-battery telemetry requires separate stock TX capture with measured voltage and verified supply limits. Full bench results pending.

Do not merge legacy XN297 reversal or diagnostic protocol exclusions as a final solution solely on this evidence. No upstream comment or PR posted by this documentation commit.
