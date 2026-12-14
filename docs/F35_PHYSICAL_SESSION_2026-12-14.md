# SAYZON F35 — physical RF calibration, 2026-12-14

**Decision:** freeze the timing investigation for this bench setup and select W520 as the candidate for a clean, non-instrumented current-upstream-driver build. This is not a production release or flight clearance.

Companion: [December 14 research log](F35_RESEARCH_LOG_2026-12-14.md). This checkpoint supersedes its pre-hardware timing hypotheses where explicitly stated. No firmware, existing release, tag or production branch is changed.

## Evidence and reproducibility

Source: operator-supplied `F35_physical_session_2026-12-141.zip` (the corrected archive including L01–L03).
SHA-256: `ce0a9c2ee96eb515d5421f0d3786fbd1e9c4a198181735693f8de4aaf2db3b97`.
ZIP integrity check passed; 162 directory and file entries. The raw ZIP is retained separately and is not embedded in this documentation commit.

The package includes PHYSICAL_TIMING_FINDINGS.md, CHANNEL_SELECTION_OBSERVATIONS.md, SCHEDULER_TIMER_WRAP_INVESTIGATION.md, analysis scripts, archived request/result/error JSON and serial logs, and three initial manual runs.

Independently counted directly from JSON report R0/R1:
- 523 runs / 855,500 slots in result.json files.
- 109 additional saved runs / 84,500 slots in error.json partial objects.
- Total bridge records: 632 runs / 940,000 slots (836,000 current driver, 104,000 legacy). Includes interrupted experiments' retained reports, not just successful experiments. These totals are not a claim of 940,000 successful transmissions or uninterrupted flight.
- Three separate manual runs add 10,000 slots, for 950,000 recorded slots overall. Manual runs are excluded from the comparison table below.
- L01: 8 runs, 32,000 slots; L02: 12 runs, 24,000 slots; L03: 12 runs, 48,000 slots. No TX timeouts across those legacy runs.

Setup: IRX4 Plus STM32, Taranis Q X7, authorized bench aircraft, EDF disconnected. Interactive console f35cal 3, source 36d77b8, current XN297 3538f18 / legacy cac6286. Both build identities recorded in logs. Flight period 3970 us. Host sends bounded requests through shared-folder Python bridge. Defaults W125/P95/D600/R700 restored and verified after completed measurements. The r13 diagnostic build is not the production firmware.

## 1. Measured timing edge

W = scheduled first TX-completion check; P = subsequent polling interval; D = completion deadline; R = listen window. These are nominal deadlines measured from scheduler SEND, not bare silicon airtime. First-check success is the observed local radio TX completion flag, not receiver acknowledgment.

Counts from all archived bridge report records at P95/D600, including saved partial runs, excluding separate manual initial measurements:

| W (us) | Current slots | Current first-check OK | Legacy slots | Legacy first-check OK |
|---:|---:|---:|---:|---:|
| 485 | 2,000 | 0 | 2,000 | 6 |
| 490 | 2,000 | 735 | 2,000 | 968 |
| 495 | 2,000 | 1,039 | 2,000 | 1,762 |
| 500 | 6,000 | 5,971 | 2,000 | 2,000 |
| 502 | 20,000 | 20,000 | — | — |
| 505 | 106,000 | 106,000 | 10,000 | 10,000 |
| 510 | 4,000 | 4,000 | — | — |
| 515 | 4,000 | 4,000 | — | — |
| 520 | 84,000 | 84,000 | 26,000 | 26,000 |
| 530 | 4,000 | 4,000 | — | — |

At W520 there were 110,000 successful first checks out of 110,000 recorded opportunities across the two drivers, zero timeouts. All 222,000 current-driver P95/D600 slots at W502–530 had first-check success. Source findings document contains several different W520 sample totals (44k, 92k) from different scopes or stale intermediate summaries; use the explicitly defined JSON count above. Legacy W505 includes L02's 2k in addition to L01's 8k.

Initial manual current baseline: 2,000 slots; every slot required four extra checks (8,000 unsuccessful checks); no timeout; observed completion detection 509–517 us, mean 513. Cold classification 2,000, warm 0. Actual flight period 3966–3974 us. W505 manual run 4,000/4,000 first-check success. Continuous spin manual run 4,000 slots, 153,600 extra checks, detection 497–517 us, mean 505. These manual counts are separate from table.

Reported spin-poll detection distributions: legacy 495–515 us, mean 503; current approximately 497–520 us, mean 505. This supports a small 2–5 us driver difference, consistent with earlier static execution-time analysis, not a proven root cause of sluggishness. Polling and detection overhead affect these times. The first-check edge is around W500 legacy / W502 current on this unit. W520 gives approximately 18–20 us nominal margin over this observed edge, not a universal worst-case guarantee.

The original 125 us poll typically occurs ~61–64 us late because SEND execution takes ~190 us. W505–530 removes this scheduling overlap (reported poll lateness <=7 us). No strict alternating cold/warm timeout cycle under validated timing. The earlier slow-start model is not representative of this bench. Warm behavior after artificially induced timeout is not characterized by the W520 success runs.

## 2. Reception and Pascal's warning

Pascal's original warning: [#1196](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196#issuecomment-7556481694). His counted-wait calibration method: [#1145](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1145#issuecomment-5147108627).

Pair rate = valid return responses at observed reply pair divided by scheduled opportunities on that pair. It is not control packet delivery rate, RF RSSI or proof of aircraft receipt of all commands. Current hardware measurements support two consecutive response positions, but full telemetry cadence is not guaranteed in every state.

E06 current driver, alternating W505 and continuous spin: spin minus W505 in percentage points = -1.8, -4.3, -3.2, -1.3, -2.5, -1.9. Mean -2.5 pp (reported paired t = -5.6). Spin worsens measured return-link reception in each pair. Legacy spin similarly lower than adjacent baseline in L01. This supports Pascal's warning about excessive probing, but the experiment changes both SPI and callback behavior, so it does not isolate an electrical RF-noise mechanism.

Reported paired W520 minus baseline, by driver/channel:

| Driver | Reply RF channel | Pairs | Mean difference (pp) |
|---|---:|---:|---:|
| Current | 30 | 10 | +1.1 |
| Current | 61 | 8 | -0.6 |
| Legacy | 49 | 6 | -0.75 |

None of these reported differences was statistically significant; not a formal equivalence trial. Do not pool drivers or channels, and note environmental variation. The L03 legacy W520/baseline pair differences independently recalculated from JSON: +10.5, -14.9, -1.1, -0.6, +0.1, +1.5 pp; mean -0.75 pp, paired t approximately -0.225. A transient reception drop in one run of each configuration should not be attributed definitively to environmental causes.

Normal five-check baseline vs single-check delayed configuration has no demonstrated reception penalty. W520 removes four out of five normal completion checks and eliminates the initial callback overlap. Continuous spin remains diagnostic only. Later RX entry (some W470–485 runs detect at ~570–590 us) had no measurable reception loss in this setup, but should not be generalized without hardware evidence.

**Root cause remains open:** original L0 and U0 25 us responsiveness difference not explained by the small measured encoder/detection difference. Both drivers show late early polling and heavy-spin reception penalties. Need matched clean builds and objective input-to-servo latency, not another speculative driver rewrite.

## 3. Timer-wrap anomaly — separate upstream investigation

Preserved E03-polling-vs-rx run 33, 2026-12-14 ~20:14:28–20:14:52 UTC. Configuration W125/P20/D600/R700, 4,000 slots, current driver.

- 243 SEND periods off by more than 50 us; range 3966–36742 us.
- Excess 36742 - 3970 = 32772 us, within 4 us of a 16-bit 0.5 us timer wrap (32768 us).
- Max completion detection 33281 us, approximately normal detection plus a wrap.
- 78,183 poll callbacks; 31,193 >20 us late; 243 abnormal periods, about 0.31% per poll callback.
- Measured slack remained ample; no host-loss/heartbeat event. Telemetry appeared in all four hop pairs during disruption, then returned to the previous pair.
- Scheduler check terminated the experiment; defaults verified restored.

Hypothesis from SCHEDULER_TIMER_WRAP_INVESTIGATION.md: a timer compare deadline at current timer count (diff == 0), combined with flag clearing/order, can miss a compare event and wait for a full wrap. Exact mechanism not proven; do not claim upstream-wide defect solely on this instrumented build. P20 was not deliberately repeated. Use P>=50 for further diagnostic polling. Preserve reproduction details, review pinned scheduler source and propose a deterministic timer model / narrowly instrumented bench test before submitting a fix to Pascal. No scheduler patch authorized here.

## 4. Aircraft response-channel observations

Initial hop set [15,45,30,61]. Positions 0–1, 2–3, 4–5, 6–7. Manual runs: channel 30 then 45 then 45. Later bridge runs predominantly channel 30. User reports no deliberate rebind, power cycle, restart or movement between these runs; only menu knob interaction to silence inactivity alarm. No causal attribution to the knob.

- E11 rejected (repeat count exceeded bridge limit); E11b actual passive control 60 x 1500 = 90,000 slots, all channel 30. Not evidence that spontaneous switching is impossible.
- First covering trial coincided with channel 30 -> 45 -> 61, with some channel-15 replies; repeated cover did not reproduce it. Not proven sync loss or interference causation.
- Three aircraft-only power cycles (one ~30 s off) returned to channel 61. Receiver memory versus deterministic reacquisition from unchanged TX state remains unresolved. Do not infer nonvolatile storage or a 1/64 probability without evidence of independent uniform selection.
- Radio off/on while module remained powered by USB (run counter continued): one change 61 -> 30, one unchanged at 30. These were radio-input interruption/reinitialization tests, not full module power cycles.
- Explicit rebind changed hop set to [18,49,33,65], replies on 49. **User confirmed RX number changed.** This explains the new identity/hop row; no demonstrated identity-initialization bug. A pure same-RX-number rebind remains untested.
- Returning to original RX number and rebinding restored original hop set and replies on 61; again identity and binding changed together.
- Legacy tests after flashing and restoring changed RX number: reply channel 49.
- P20 disruption produced responses in all hop pairs.

Selective listening remains deferred. Aggregate TQly normalization could use 128 slots/32 expected replies if the cadence is verified across states, independent of channel selection, but do not implement yet. A long no-reply period in stock evidence prevents assuming fixed cadence globally.

Bind-related gaps and reinitialization can trigger bridge scheduler/report validation; record these as binding transitions rather than automatically interpreting as flight timing bugs.

## 5. Interactive console and bridge milestones

r11/r12/r13 were separate bench diagnostic iterations. r13 physical USB smoke test on COM4 passed: f35cal 3, src 36d77b8, current emu 3538f18, defaults W125/P95/D600/R700/T3970. Legacy equivalent used for L01–L03.

Physical safety tests: S01 STOP cancelled in-run, K issued and defaults verified; S02 deliberately suspended host, firmware heartbeat watchdog cancelled run and restored defaults (expected failure record). Not an emergency hardware RF-off guarantee. STOP is not a persistent latch; terminate the bridge to prevent subsequent queued experiments. Keep EDF disconnected and operator supervision for bench experiments.

Research workflow demonstrated: host submits bounded identify/measure/sweep requests through shared directory; local Windows Python bridge owns COM port, checks firmware ID, collects raw/parsed results, restores defaults. STM32 performs all real-time actions locally. No host AI in microsecond control loop. Long fixed sleep calls in agent orchestration caused missed request rejection/start transitions; require short status polling and explicit active-experiment verification before requesting intervention. Validate queue limits and do not queue dependent experiments blindly.

Host-side note: late buffered serial-line delivery was corrected in the archived r14 host buffer-fix script; firmware not changed by that fix. Future programmable packet, identity, hopping and conditional receiver-emulation capabilities remain proposed, not implemented in this console.

## 6. Clean candidate specification and acceptance gates

Recommended next experiment: build a separate non-instrumented W520 variant from the frozen U4 battery candidate with the unmodified current upstream XN297 driver. Minimal source delta only:
- flight first completion check W=520 us; acquisition unchanged;
- P=95 us fallback, **clamp to remaining D=600 us** (second check at 600, never 615);
- R=700 us from RX transition, T=3970 us absolute nominal flight cadence;
- existing bind, identity, packet generation, battery freshness, warning and cooldown semantics unchanged;
- no USB debug stack, no diagnostic timing counters, no link-quality normalization, no selective listening, no timer-race fix bundled;
- preserve V10, U4, LQ, diagnostic artifacts and all release tags.

Acceptance: reproduce pinned toolchain and config; inspect source and disassembly deltas; hash BIN/ELF; verify actual timing on non-instrumented firmware, bind and reconnect; compare responsiveness with U4, V10 and L0 on same hardware; compare temperature/voltage conditions and hardware variants; evaluate TX deadline fallback, failsafe, range and controlled flight before promoting. The 110,000 observed successful W520 checks justify proceeding on this module, not a universal reliability guarantee. No candidate built or released in this documentation checkpoint.

Optional remaining bench tests: long aircraft-off and unchanged-RX-number rebind; characterize channel selection separately. Next major development milestone after clean W520 validation: narrow runtime packet overrides, automatic CRC and timestamped response capture, followed by programmable identity/hops and receiver emulation. Preserve safety boundaries and measured baseline.

## 7. Reproduce the count table from the original ZIP

Python standard library only; run against the corrected archive named above. This counts stored report slots, not an estimate based on elapsed time.

```python
import collections
import json
import sys
import zipfile

z = zipfile.ZipFile(sys.argv[1])
assert z.testzip() is None
totals = collections.Counter()
grid = collections.defaultdict(lambda: [0, 0, 0, 0])
for name in z.namelist():
    if not name.endswith(("result.json", "error.json")):
        continue
    d = json.loads(z.read(name))
    kind = "result" if name.endswith("result.json") else "partial"
    if kind == "partial":
        d = d.get("partial") or {}
    driver = d.get("firmware", {}).get("driver", "unknown")
    for run in d.get("runs", []):
        report = run["report"]
        q, t = report["R0"], report["R1"]
        totals[(kind, "runs")] += 1
        totals[(kind, "slots")] += q["slots"]
        totals[(driver, "slots")] += q["slots"]
        if q["P"] == 95 and q["D"] == 600:
            a = grid[(driver, q["W"])]
            a[0] += 1
            a[1] += q["slots"]
            a[2] += t["first"]
            a[3] += t["to"]
print(totals)
for key, counts in sorted(grid.items()):
    print(key, counts)  # runs, slots, first-check OK, timeouts
```

**Status:** physical calibration evidence documented; W520 candidate recommended; clean build and flight validation pending. No claim of formal upstream review, universal timing, or a resolved original responsiveness root cause.
