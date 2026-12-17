#!/usr/bin/env python3
"""Mandatory identity table: runs the V13 firmware function (harness 'ident' mode) on each identity and compares
with the expected row and traversal. Evidence status per row is taken from the Dec 17 evidence matrix
(RC-Protocol-Lab research/f35-sgf22-final-findings-20261217 @ 6e624664). Usage: validate_table.py H13 OUT_MD"""
import subprocess, sys
H13, OUT = sys.argv[1:3]
ROWS = [[12, 42, 27, 57], [15, 45, 30, 61], [18, 49, 33, 65], [21, 52, 36, 68], [24, 55, 39, 71]]
T1 = [  # identity, expected row, expected traversal, what is directly measured
 ('08 00 92', 4, '24-39-55-71', 'stock TX1 capture (factory traversal) + receiver recovery order (retain-one, preferred)'),
 ('08 00 B1', 0, '12-57-42-27', 'stock TX2 capture (factory traversal) + receiver recovery order (declared confirmation)'),
 ('08 00 8E', 0, '12-27-42-57', 'receiver recovery order (retain-one, preferred, exploratory); no factory capture'),
 ('08 00 97', 4, '24-71-39-55', 'receiver recovery order (declared confirmation); no factory capture'),
 ('08 00 93', 0, '12-57-27-42', 'receiver recovery order (declared prospective prediction passed, 10/12 transitions); no factory capture'),
 ('2F 00 3D', 3, '21-52-36-68', 'receiver recovery order (declared selector test passed); no factory capture'),
]
T2 = [  # identity, expected row, evidence
 ('08 01 92', 0, 'direct row test C1 (row 0 answers, row 4 silent); traversal formula-predicted only'),
 ('08 02 92', 1, 'direct row test B (row 1 in runs 2-3; run 1 NEITHER; conditional); traversal formula-predicted only'),
 ('08 01 91', 4, 'direct row test C2 (row 4); selector test inconclusive; traversal formula-predicted only'),
 ('88 00 92', 1, 'direct row test D (8-bit wrap; full width would give row 2); traversal formula-predicted only'),
 ('08 02 F7', 1, 'direct row test F (three-hypothesis discriminator); traversal formula-predicted only'),
]
def fw(ident):
    out = subprocess.run([H13, 'ident'] + ident.split(), capture_output=True, text=True, check=True).stdout.split()
    ch = list(map(int, out)); row = [r for r in range(5) if sorted(ROWS[r]) == sorted(ch)]
    return (row[0] if row else -1), '-'.join(map(str, ch))
fail = 0; L = ['# V13 identity validation (firmware function F35_set_hops on the host)\n',
 '## Required traversal table\n', '| Identity | Sum (full / 8-bit) | Expected row | V13 row | Expected traversal | V13 traversal | Result | What is directly measured |', '|---|---|---|---|---|---|---|---|']
for ident, er, et, ev in T1:
    b = [int(x, 16) for x in ident.split()]; r, t = fw(ident); ok = r == er and t == et; fail += not ok
    L.append('| %s | %d / %d | %d | %d | %s | %s | %s | %s |' % (ident, sum(b), sum(b) & 255, er, r, et, t, 'PASS' if ok else 'FAIL', ev))
L += ['', '## Required row table (nonzero middle byte or overflow)\n', '| Identity | Sum (full / 8-bit) | Expected row | V13 row | V13 traversal (formula prediction, not measured) | Result | Evidence |', '|---|---|---|---|---|---|---|']
for ident, er, ev in T2:
    b = [int(x, 16) for x in ident.split()]; r, t = fw(ident); ok = r == er; fail += not ok
    L.append('| %s | %d / %d | %d | %d | %s | %s | %s |' % (ident, sum(b), sum(b) & 255, er, r, t, 'PASS' if ok else 'FAIL', ev))
L += ['', 'Note: V11 and V13 generate F35 identities with a middle byte of 00 (unchanged identity generation), so the second table '
      'is exercised through the hop function only; those identities cannot be produced by the module from an RX number.', '',
      'Result: %s' % ('ALL PASS' if not fail else '%d FAILURES' % fail)]
open(OUT, 'w').write('\n'.join(L) + '\n'); print('\n'.join(L[-1:])); sys.exit(fail != 0)
