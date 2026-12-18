#!/usr/bin/env python3
"""Compares the independent re-decode of the raw captures (corpus_scan output) with vectors/observed_frames.json."""
import json
import os
import sys

here = os.path.dirname(os.path.abspath(__file__))
obs = {f["plaintext"]: f for f in json.load(open(os.path.join(here, "..", "vectors", "observed_frames.json")))["frames"]}
mine, dup, tim, tot = {}, [], [], []
for l in open(sys.argv[1]):
    p = l.split()
    if p[0] == "P":
        mine[p[1]] = (int(p[2]), int(p[3]), p[4])
    elif p[0] == "D":
        dup.append(p[1:])
    elif p[0] == "T":
        tim.append(p[1:])
    else:
        tot.append(l.strip())
ok = set(mine) == set(obs) and all(mine[k][2] == obs[k]["captured_block_hex"] for k in obs)
print("distinct frames: handoff %d, re-decode %d, same set %s" % (len(obs), len(mine), set(mine) == set(obs)))
print("zero-error captured block identical for %d of %d" % (sum(1 for k in obs if k in mine and mine[k][2] == obs[k]["captured_block_hex"]), len(obs)))
print("valid frames: handoff %d (capped at 3000 raw lines per segment), re-decode %d (no cap)" % (sum(f["count"] for f in obs.values()), sum(v[0] for v in mine.values())))
tx = [k for k in mine if k[2:6] != "CADE"]
rx = [k for k in mine if k[2:6] == "CADE"]
for n, s in (("transmitter", tx), ("receiver", rx)):
    a, z = sum(mine[k][0] for k in s), sum(mine[k][1] for k in s)
    print("%s frames %d, zero corrected bits %d (%.2f%%)" % (n, a, z, 100.0 * z / a))
agg = {}
for d in dup:
    agg[(d[0], d[1], d[3])] = agg.get((d[0], d[1], d[3]), 0) + int(d[4])
for k in sorted(agg):
    print("second copy: %s %s at %s bits (%d us): %d" % (k[0], k[1], k[2], int(k[2]) * 4, agg[k]))
g = {}
for t in tim:
    g.setdefault((t[0], t[1]), []).append(int(t[5]))
for k in sorted(g):
    print("spacing: %s %s median per segment %d..%d us over %d segments" % (k[0], k[1], min(g[k]), max(g[k]), len(g[k])))
for t in tot:
    print(t)
sys.exit(0 if ok else 1)
