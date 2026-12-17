# V13 bench validation plan (prepared, not executed)

**Hardware:** IRX4 Plus (STM32, AETR build), Q X7, SAYZON F-35. **Firmware:** `F35_V13_AETR.bin` (SHA-256 `3276faf4…ab34`), and V11 `F35_V11_AETR.bin` (`c47958a6…a14d`) for comparison.

**Safety, for every test:**
- EDF/motor physically disconnected; throttle low before power-up.
- Nothing is flashed, and no test is started, without your approval.
- Back up the current module firmware first.

**Identity and RX number.**
- The bench records show this module's own F35 identity as **2F 00 3D**. Call the RX number that produces it n0 (normally the model's RX number).
- Each RX number above n0 adds 1 to the last identity byte:

  | RX number | Identity | Row | Channels in V13 order | V11 order |
  |---|---|---|---|---|
  | n0 | 2F 00 3D | 3 | 21-52-36-68 (table) | 21-52-36-68 (same) |
  | n0+1 | 2F 00 3E | 4 | 24-71-55-39 (descending) | 24-55-39-71 |
  | n0+2 | 2F 00 3F | 0 | 12-27-42-57 (ascending) | 12-42-27-57 |
  | n0+3 | 2F 00 40 | 1 | 15-61-30-45 (table reversed) | 15-45-30-61 |
  | n0+4 | 2F 00 41 | 2 | 18-49-33-65 (table) | 18-49-33-65 (same) |

- A new RX number means a new identity, so the aircraft must be bound again.

**Record for each test:**
- bind result and time to ACK (radio bind tone ending);
- whether telemetry A1/A2 appears;
- control response of each surface;
- any interruption, with how long it lasted and when.

| # | Test | Steps | Pass criteria |
|---|---|---|---|
| 1 | Bind and control, own identity | RX n0. Power the aircraft, Bind on the radio, wait for bind end. Move each stick and switch. | Binds; A1/A2 telemetry appears; every surface follows its stick in the correct direction. This identity's order equals V11's, so it is the regression baseline for V13. |
| 2 | Nonzero middle byte | **Not possible with V13 as built.** The F35 identity generator (unchanged from V11) always sends a middle byte of 00, and the RX number cannot change it. The receiver's three-byte row rule was already measured with HOPDIAG 3.4.1 (C1, C2, F). | Needs your decision (see below). |
| 3 | Byte-sum overflow | **Not reachable on this module.** id0 + id2 exceeds 255 only for a last byte ≥ D1 with id0 = 2F, which is beyond RX 0–63. Overflow handling is verified exhaustively on the host, and was measured on hardware with 88 00 92 (D). | Needs your decision (see below). |
| 4 | All five rows | RX n0+1, n0+2, n0+3, n0+4 (with n0 already done in test 1). Bind each, then 60 s of stick movement each. | Each binds and controls normally. n0+1 to n0+3 use the three orders V11 never sent. |
| 5 | Transmitter power loss | Bound and running on the bench at n0+1. Switch the radio off for 5 s, then on. | Control resumes without a new bind; note the recovery time. |
| 6 | Receiver power loss | At n0+1, unplug the aircraft battery for 5 s, then reconnect. | Reconnects without a new bind; control and telemetry resume. |
| 7 | Flight modes, trims, throws | At n0 and at n0+2. CH5 in all three positions; CH6 AUX; full stick throws; radio trims. | Same behaviour as V11: three X-PILOT modes, AUX function, full throws. Trims are sent neutral in V11 and V13 alike, so radio trims act only through the channel values. |
| 8 | V11 comparison | Same RX number (n0+1, where the order differs), same radio position, same aircraft placement. Run alternately: V11 5 min, then V13 5 min, then V11 5 min, then V13 5 min, with gentle continuous stick movement. | Count interruptions or twitches per run and note telemetry dropouts. Report the result without claiming improvement: a bench comparison does not show a flight benefit. |

## Decisions needed for tests 2 and 3

Choose one:

1. **Accept the existing hardware evidence.** HOPDIAG 3.4.1 measured C1, C2, D and F, and the host checks cover every identity. Skip 2 and 3 on V13.
2. **Overflow test only, from a separate test build.** Use the existing `FORCE_GLOBAL_ID` option so that RX numbers produce, for example, 88 00 92 (row 1, selector 2) and nearby overflowing identities. This changes the module ID, so it is a test-only build, not V13 itself. A nonzero middle byte would still not be possible.
3. **Middle-byte test.** This needs a change to identity generation. That is outside V13's brief ("preserve the existing identity generation") and would be a separate change.
