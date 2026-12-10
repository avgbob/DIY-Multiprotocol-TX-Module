# F35 native-style scheduler — Candidate B

Candidate B is forked from Candidate A's code state at `55cdab97564e20fdadd972c4e1b366bcca24256a`.

No scheduler behavior is changed in the initial fork. This preserves an attributable baseline. Scheduler modifications must be separate commits and must preserve:

- 3,970 us application cadence
- Two distinct packets per frequency
- Existing F35 bind/A1 behavior
- Receiver response opportunities
- PID and application sequence progression

Candidate B must be compared directly with Candidate A. Do not infer that fewer callback states or fewer RF transitions are correct without packet/timing regression evidence.

## Planned controlled scheduler experiments

Each experiment must be independently reviewable:

1. Preserve current callback phase boundaries but consolidate elapsed-time handling.
2. Evaluate standby/CE handling without changing packet cadence.
3. Evaluate scheduled phase deadlines relative to the previous deadline.
4. Compare polling loops and timeout accounting.
5. Only then consider removing redundant RF transitions.

No experiment may change packet contents, identity, hopping table, address generation or XN297 semantics.

## Required dynamic counters

Diagnostic-only builds may expose:

- Callback count
- Maximum callback gap
- TX polling iterations
- TX timeout count
- RX-window entries
- RX response count
- UART contention indicators

Do not add per-packet serial logging to Candidate B itself.
