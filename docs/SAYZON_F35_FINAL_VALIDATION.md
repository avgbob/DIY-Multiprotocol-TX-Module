# F35 final validation and submission audit — December 9, 2026

Research candidate: cac628697a4935f563d587900c8ae41d4c31b6e6. Clean submission: d655607b356efdc34ad5e81bb8b0a671e98a7201, based directly on upstream master 1056d13dadc679ee78ec46277ea32851b49d64fb. The clean branch is five commits ahead, zero behind as checked today, with only the SGF22 driver, subtype enum/registration, protocol documentation and self-contained host test. The driver blob is identical to the research candidate. No PR has been opened, no maintainer comment posted and no releases changed.

## Review against Pascal's comments

- [Identity and timing review](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7556481694): two framework-derived bytes, zero middle, CRC8/07 and shared carry-corrected hopping selector replace hardcoded data. Two captured and two generated identities passed the earlier diagnostic. No combined-candidate hardware results yet.
- [Bind ending](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7557645879): End_Bind reduces counter to two; acquisition exits locally after two callbacks, confirmation sends the reduced remaining count. Flight entry sets BIND_DONE and installs flight address. This matches the requested local reconnect behavior, not proof of receiver acceptance.
- RF completion polling first checks at 125 us instead of 25, then at 25-us intervals through 600. Shared timer/handler; nominal 15910/3970-us cadence preserved in callback arithmetic. For an 8/9-byte payload, encoded framing consumes roughly 16/17 bytes before radio overhead and startup. First-poll selection is plausible, not measured. Completion detection can move the 700-us RX window relative to actual airtime. Validate acquisition and reconnect on target.
- Last A1 submission calls F35_start_flight in the same callback, writing address registers while the last packet may still be transmitting. This is inherited, not proven safe by mocked tests. Consider a separate wait-for-completion state if measured behavior or maintainer review indicates a problem. Do not silently assert 14 completed on-air transmissions.
- Existing SGF22 shared selector and legacy control path preserve the original formula and CX10 overrides; new host smoke checks cover legacy subtype initial channel, row, override, bind counter and first callback. Full legacy hardware regression untested.
- Upstream XN297_EMU differs from the research baseline (new scramble/CRC internals); clean-source behavior must not be inferred from the old build. The common enhanced receive routine also uses decoded PCF length to index its buffer without explicitly enforcing the requested length. This is an inherited shared-driver concern, not evidence of a demonstrated F35 failure; raise separately with maintainer if appropriate.
- F35 currently retains raw status mapped to v_lipo1 and dummy RSSI; values are uncalibrated and must not be relied on as pack voltage or link strength. Flag for maintainer decision rather than presenting telemetry as verified.
- Traversal remains the known-working table order intentionally. Sequence recurrence corrected; cross-channel phase and RX03 nonzero-middle rule unresolved.

## Build provenance

[Dedicated CI run](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48404441651) was queued when this audit was written. It builds the pinned research and clean source revisions, runs host checks, pins Arduino CLI 0.32.2 and STM32 core 1.3.1, uses AIR/AETR/serial with bootloader, uploads separately named artifacts including configuration, source SHA and SHA256SUMS. No release publishing in this workflow. The previously reported local research binary hash is 267e95610e09ca4a75dd9a0daefea06b94bed96b2fa4034d9b6cfd6ae2be377a; do not assume CI reproduces this until checked. Local execution environment lacks Arduino CLI, ARM compiler and GitHub DNS, so no independently rebuilt binary is claimed.

## Bench validation (one aircraft)

Use clean-upstream artifact only after CI passes, verify its included checksum and source SHA. Keep prior known-good module firmware. Secure aircraft, electrically disconnect EDF, leave throttle low, disable other transmitters. Use external MULTI SGF22 F35, AETR. Ensure receiver and module are powered off before changing model slots. Record receiver LED, radio bind indication and actual movement separately.

1. Choose one model RX number. Bind normally; verify aileron/elevator/rudder and CH5 response. If this fails, restore known-good diagnostic and establish baseline; stop candidate testing.
2. Power-cycle receiver only; test controls. Power-cycle module/radio with receiver already paired; terminate bind if needed and verify reconnect. Record elapsed acquisition/reconnect and whether early termination enters usable flight.
3. Repeat normal bind and reconnect with two or more distinct RX numbers. Each model change may start auto-binding, so this alone does not prove isolation. Never infer model isolation from ordinary slot switches.
4. Isolation: bind identity A, power receiver off, select B with receiver still off, terminate B's bind and wait until module is in flight. Power receiver on, test whether B controls it without sending A0/A1 while receiver is powered. Power receiver off, restore A, end bind with receiver still off and then power it on; verify A recovers without rebinding. This tests isolation on the single available aircraft only; if radio reinitiates pairing on receiver power-up or test status is unclear, mark inconclusive. 
5. With successful A, switch module off and observe surface behavior. Motor remains disconnected. Record time and final surface state, not a claim of throttle failsafe or safe flight. Restore RF and test reconnection.
6. Restore original pairing/firmware if needed.

The actual master ID is not supplied. For a known low 16-bit master M and receiver number r, id=(M+r)&65535, a=id>>8, z=id&255, row=((a+z)&255)%5. Address is 55 a 00 z CRC8/07. Select slots covering all five rows and a carry case when the module's ID permits. The identity may be captured with an existing sniffer only if needed; do not demand a large new capture. Do not force an ID merely to claim production validation.

## Draft response (not posted)

Thanks Pascal — your suggestions were very helpful. We obtained another stock TX identity (08 00 B1), with flight address 55 08 00 B1 FD and the SGF22 row-0 frequency set. CRC-8/07 over the first four displayed address bytes reproduces both stock suffixes. On one aircraft, the earlier diagnostic successfully bound, controlled and reconnected using both stock identities and generated 0D 00 92 and 09 00 92, spanning rows 0 and 4. A nonzero-middle experiment failed, so the candidate keeps that byte zero.

The updated subtype uses the framework model-ID bytes and shares SGF22's hop calculation. I consolidated the TX completion wait and timer, deferred the first completion check to 125 us, and implemented the bind-end countdown so the module can enter flight for reconnect. Stock capture analysis also supports advancing the application sequence once per full hopping cycle. Exact traversal remains conditional, so the working order is retained.

Clean review branch: https://github.com/avgbob/DIY-Multiprotocol-TX-Module/compare/pascallanger:master...avgbob:sayzon-f35-clean-submission (or the fork's compare view). The combined version is pending hardware validation; the earlier four successes should not be attributed to this new binary. Research evidence and reproduction: https://github.com/avgbob/DIY-Multiprotocol-TX-Module/tree/c83fc5a88cbb519e9fab64d31620818dad4f1539/docs/f35-math .
