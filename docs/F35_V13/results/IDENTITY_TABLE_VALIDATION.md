# V13 identity validation (firmware function F35_set_hops on the host)

## Required traversal table

| Identity | Sum (full / 8-bit) | Expected row | V13 row | Expected traversal | V13 traversal | Result | What is directly measured |
|---|---|---|---|---|---|---|---|
| 08 00 92 | 154 / 154 | 4 | 4 | 24-39-55-71 | 24-39-55-71 | PASS | stock TX1 capture (factory traversal) + receiver recovery order (retain-one, preferred) |
| 08 00 B1 | 185 / 185 | 0 | 0 | 12-57-42-27 | 12-57-42-27 | PASS | stock TX2 capture (factory traversal) + receiver recovery order (declared confirmation) |
| 08 00 8E | 150 / 150 | 0 | 0 | 12-27-42-57 | 12-27-42-57 | PASS | receiver recovery order (retain-one, preferred, exploratory); no factory capture |
| 08 00 97 | 159 / 159 | 4 | 4 | 24-71-39-55 | 24-71-39-55 | PASS | receiver recovery order (declared confirmation); no factory capture |
| 08 00 93 | 155 / 155 | 0 | 0 | 12-57-27-42 | 12-57-27-42 | PASS | receiver recovery order (declared prospective prediction passed, 10/12 transitions); no factory capture |
| 2F 00 3D | 108 / 108 | 3 | 3 | 21-52-36-68 | 21-52-36-68 | PASS | receiver recovery order (declared selector test passed); no factory capture |

## Required row table (nonzero middle byte or overflow)

| Identity | Sum (full / 8-bit) | Expected row | V13 row | V13 traversal (formula prediction, not measured) | Result | Evidence |
|---|---|---|---|---|---|---|
| 08 01 92 | 155 / 155 | 0 | 0 | 12-57-27-42 | PASS | direct row test C1 (row 0 answers, row 4 silent); traversal formula-predicted only |
| 08 02 92 | 156 / 156 | 1 | 1 | 15-45-30-61 | PASS | direct row test B (row 1 in runs 2-3; run 1 NEITHER; conditional); traversal formula-predicted only |
| 08 01 91 | 154 / 154 | 4 | 4 | 24-39-55-71 | PASS | direct row test C2 (row 4); selector test inconclusive; traversal formula-predicted only |
| 88 00 92 | 282 / 26 | 1 | 1 | 15-30-45-61 | PASS | direct row test D (8-bit wrap; full width would give row 2); traversal formula-predicted only |
| 08 02 F7 | 257 / 1 | 1 | 1 | 15-61-45-30 | PASS | direct row test F (three-hypothesis discriminator); traversal formula-predicted only |

Note: V11 and V13 generate F35 identities with a middle byte of 00 (unchanged identity generation), so the second table is exercised through the hop function only; those identities cannot be produced by the module from an RX number.

Result: ALL PASS
