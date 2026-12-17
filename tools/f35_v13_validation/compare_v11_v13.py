#!/usr/bin/env python3
"""V11 vs V13 packet-stream comparison on the host harness.
Usage: compare_v11_v13.py H11 H13 OUT_DIR
For every SGF22 sub protocol, identity and start state (bind / already bound) both harness builds are run for the same
number of callbacks with the same stick script. Sub protocols other than F35 must give byte-identical event streams.
For F35 the streams must be identical once RF channel values are masked; the flight channel sequence must equal the
expected V13 traversal, the bind channel must stay 28, and every flight channel of V11 and V13 must be in the same row."""
import subprocess, sys, os
H11, H13, OUT = sys.argv[1:4]
os.makedirs(OUT, exist_ok=True)
ROWS = [[12, 42, 27, 57], [15, 45, 30, 61], [18, 49, 33, 65], [21, 52, 36, 68], [24, 55, 39, 71]]   # SGF22 table order
SORTED_PERM = [[0, 2, 1, 3], [0, 3, 2, 1], [0, 1, 2, 3], [0, 3, 1, 2]]
def expected(a, b, c):
    s = (a + b + c) & 0xFF
    srt = sorted(ROWS[s % 5]); return [srt[i] for i in SORTED_PERM[s & 3]]
def trace(h, sub, ident, bind, n):
    return subprocess.run([h, 'trace', str(sub), '%08X' % ident, str(bind), str(n)], capture_output=True, text=True, check=True).stdout.splitlines()
IDS = [0x0892, 0x08B1, 0x088E, 0x0897, 0x0893, 0x2F3D, 0x8892, 0x0000, 0xFFFF, 0xD1F0, 0x1234] + [0x2F3D + k for k in range(1, 20)]
N = 3000
fail = 0; rows = []
for sub in range(6):
    for ident in IDS:
        for bind in (0, 1):
            t11, t13 = trace(H11, sub, ident, bind, N), trace(H13, sub, ident, bind, N)
            if sub != 5:
                same = t11 == t13
                rows.append((sub, '%04X' % ident, bind, len(t11), 'identical' if same else 'DIFFERENT', ''))
                fail += not same; continue
            mask = lambda t: [l.rsplit(' ', 1)[0] if ' RFCH ' in l else l for l in t]
            same_masked = mask(t11) == mask(t13)
            ch13 = [int(l.split()[2]) for l in t13 if ' RFCH ' in l]
            ch11 = [int(l.split()[2]) for l in t11 if ' RFCH ' in l]
            id0, id2 = ident >> 8 & 0xFF, ident & 0xFF
            exp = expected(id0, 0, id2)
            flight13 = [c for c in ch13 if c != 28]; flight11 = [c for c in ch11 if c != 28]
            bind_ok = all(c == 28 for c in ch13[:len(ch13) - len(flight13)])
            seq_ok = len(flight13) > 100 and all(flight13[i] == exp[i % 4] for i in range(len(flight13)))
            row11 = set(flight11); row_ok = set(flight13) == row11 and len(flight13) == len(flight11)
            n_diff = sum(1 for a, b in zip(t11, t13) if a != b)
            ok = same_masked and seq_ok and bind_ok and row_ok
            fail += not ok
            rows.append((sub, '%04X' % ident, bind, len(t11), 'F35 ok' if ok else 'F35 FAIL',
                         'lines differing %d, all RFCH; V11 %s -> V13 %s' % (n_diff, '-'.join(map(str, flight11[:4])), '-'.join(map(str, flight13[:4])))))
            if (ident in (0x0892, 0x2F3D)) and bind == 1:
                open(os.path.join(OUT, 'trace_F35_%04X_bind_V11.txt' % ident), 'w').write('\n'.join(t11[:400]) + '\n')
                open(os.path.join(OUT, 'trace_F35_%04X_bind_V13.txt' % ident), 'w').write('\n'.join(t13[:400]) + '\n')
with open(os.path.join(OUT, 'v11_v13_stream_comparison.tsv'), 'w') as f:
    f.write('sub_protocol\tid_bytes_2_3\tbind_start\tevents\tresult\tnote\n')
    for r in rows: f.write('\t'.join(map(str, r)) + '\n')
names = ['F22', 'F22S', 'J20', 'CX10', 'T28', 'F35']
for s in range(6):
    rs = [r for r in rows if r[0] == s]
    print('%-5s runs=%d ok=%d' % (names[s], len(rs), sum(1 for r in rs if r[4] in ('identical', 'F35 ok'))))
print('comparison failures:', fail)
sys.exit(fail != 0)
