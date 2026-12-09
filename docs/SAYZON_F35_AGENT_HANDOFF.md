# Agent handoff — SAYZON 40 mm EDF F35
Latest hardware evidence: [Aircraft 1 results and RX 03 decision matrix](SAYZON_F35_RX03.md). Four configurations passed bind, controls and reconnect. Begin with the existing-binary repeat in that report; 05/06 are proposed only.
Current evidence: [December second stock identity and CRC-8 suffix candidate](SAYZON_F35_DECEMBER.md). The one-identity statements below describe the earlier October evidence.
As of 2026-12-09. Repository avgbob/DIY-Multiprotocol-TX-Module. Owner avgbob (Mister Gassy). Goal: upstreamable SGF22-family subtype, not simply a working fixed-ID demo.
## Read first
1. [Roadmap](SAYZON_F35_ROADMAP.md)
2. [Evidence ledger](SAYZON_F35_EVIDENCE_LEDGER.md)
3. [Identity experiment matrix](SAYZON_F35_IDENTITY_TEST_MATRIX.md)
4. [Pascal's actual technical review](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7556481694) and [bind-end clarification](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7557645879).
5. [PR4](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/pull/4), [review packet](SAYZON_F35_UPSTREAM_REVIEW_PACKET.md), [refactor notes](SAYZON_F35_V7_CLEAN_REFACTOR.md), [community evidence](SAYZON_F35_COMMUNITY_VIDEO_LEADS.md), [raw inventory](captures/README.md).
6. [Complete original ZIP](https://github.com/user-attachments/files/33471553/SAYZON_F35_REDISCOVERED_XN297DUMP_LOGS_20261002-03.zip). If download is inaccessible ask owner to supply original ZIP; six originals are in captures/ but not the full corpus. Never pretend an archive has been parsed if unavailable.
## Current state
Owner has two physical F35 aircraft, only ONE stock TX remaining, possibly replacement but uncertain. October stock identity captured once; same fixed-ID v7 controls two aircraft. Radio Q X7 + external STM32 iRangeX IRX4 Plus. TJ independently reports v7 beta flight on Zorro internal 4-in-1, AETR, EdgeTX 2.8.4-RM-Build, MULTI 1.3.4.74 Bind; exact binary hash unknown. No v8 flight or release-standard failsafe validation.
Known v7 binary release https://github.com/avgbob/DIY-Multiprotocol-TX-Module/releases/tag/sayzon-f35-v7-exp.1 SHA256 3d1f1361cb77f2878216e52c040e12828ad88cb7046fcdeaf403e28a7a235479. PR4 local bench artifact 116608 bytes SHA256 75c16b30692b6c357ed89cc534754917cf2215ad6705ebdedd253fba47d64f33. v8 release https://github.com/avgbob/DIY-Multiprotocol-TX-Module/releases/tag/sayzon-f35-v8-exp.1 ; verify its actual binary provenance before equating it to PR4 artifact.
## Maintainer guidance
Pascal reviewed Dec 9. Main merge blocker one valid address/hop set. Proposed changing A0/A1 identity and derived flight address and testing SGF22 rows, suffix possibly A0[1]+A0[2]. Delay first TX-completion poll until near normal transmission end; consolidate duplicate timers/states. Manual End_Bind counter=2 may count down into flight, allowing reconnect; no need for separate cancelled state solely to avoid flight packets. This is guidance not approval or merge guarantee.
## Operating rules
Use existing captures first. Record source commit SHA, archive checksum, parser version, command, output and limitations. Separate direct observations, human reports, hypotheses, host tests, target compilation and physical tests. Do not change known-working branches/releases, silently rewrite historical evidence, post to upstream, or merge without owner direction. No speculative voltage conversions or feature labels. Keep motor disconnected for active experiments.
## Resume next
Offline audit is first: recover archive, build reproducible parser, compare all bind identities and status values including D0, check PCF bit naming and timestamps, produce machine-readable results. Then generate identity vectors and test firmware in separate branch. Roadmap milestones remain unchecked until evidence artifacts are committed. No new firmware or analyzer has been implemented by this handoff.
