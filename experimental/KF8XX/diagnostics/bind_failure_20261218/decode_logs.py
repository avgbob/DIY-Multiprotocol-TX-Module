#!/usr/bin/env python3
"""Decodes every @raw record of the bind investigation logs. Output: packets.csv + per-record classification."""
import csv, sys, os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'tests'))
import kf8xx_tool as K
ANC = [int(b) for b in '111001111110011111100111']
PRE = [int(b) for b in '10101010111001101110011111100111']
def bits_of(b): return [(x >> (7 - i)) & 1 for x in b for i in range(8)]
def by(bits): return bytes(sum(bits[k + i] << (7 - i) for i in range(8)) for k in range(0, len(bits) - 7, 8))
def kind(pt):
    if pt[1:3] == b'\xCA\xDE': return 'aircraft'
    if all(x <= 83 for x in pt[5:9]) and pt[6] != 0x80:
        return 'bind_unpaired' if pt[9:12] == b'\xED\xED\xED' else 'bind_paired'
    return 'operational'
def analyse(sync, hx):
    raw = bytes.fromhex(sync) + bytes.fromhex(hx)
    b = bits_of(raw)
    best = None
    for p in range(0, len(b) - 264):
        if b[p:p + 24] != ANC: continue
        blk = by(b[p + 24:p + 264])
        pt, e = K.decode(blk)
        outer = K.crc_ccitt(K.ADDR + pt[:13]) == (pt[13] << 8 | pt[14])
        if outer:
            q2 = None
            for q in range(p + 24 + 240, len(b) - 31):
                if b[q:q + 32] == PRE: q2 = q - (p + 24 - 48); break
            return dict(ok=True, align=p + 24 - 32, pt=pt, err=e, blk=blk, dup=q2)
        if best is None or e < best[1]: best = (p, e, pt)
    if best: return dict(ok=False, reason='address found, outer check failed (best path errors %d)' % best[1], align=best[0] + 24 - 32)
    return dict(ok=False, reason='no address pattern', align=None)
rows = []
for path, name in [(a.split('=')[1], a.split('=')[0]) for a in sys.argv[1:]]:
    seg, sync, ch, marker = -1, '', None, 'start'
    for n, l in enumerate(open(path, errors='replace'), 1):
        p = l.split()
        if len(p) < 4: continue
        if p[2] == 'M': marker = ' '.join(p[3:])
        elif p[2] == '>' and p[3] == 'sync' and len(p) > 4: sync = p[4]
        elif p[2] == '>' and p[3] == 'preset': sync = ''
        elif p[2] == '>' and p[3] == 'ch': ch = int(p[4])
        elif p[2] == '>' and p[3] == 'rxraw': seg += 1
        elif p[2] == '<' and p[3] == '@raw':
            rssi = next((x[5:] for x in p[7:] if x.startswith('rssi=')), '')
            r = analyse(sync, p[6])
            row = dict(file=name, line=n, host_time=p[0], host_mono=p[1], dongle_us=int(p[4]), tuned_ch=ch, seg=seg, marker=marker, rssi=rssi, raw_len=len(p[6]) // 2, ok=r['ok'], align_bits=r.get('align'), reason=r.get('reason', ''))
            if r['ok']:
                pt = r['pt']; k = kind(pt)
                inner = K.crc_modbus(pt[5:12]) == (pt[1] << 8 | pt[12]) if k != 'aircraft' else ''
                row.update(kind=k, plaintext=pt.hex().upper(), fec_corrected=r['err'], inner_ok=inner, id=(pt[3:6] if k == 'aircraft' else pt[2:5]).hex().upper(),
                           field9_11=pt[9:12].hex().upper(), table=' '.join(str(x) for x in pt[5:9]) if k.startswith('bind') else '', thr='%02X' % pt[5] if k == 'operational' else '', steer='%02X' % pt[8] if k == 'operational' else '',
                           second_copy_bits=r['dup'] if r['dup'] else '', coded=r['blk'].hex().upper(), sum_ok=(pt[6] == sum(pt[1:6]) & 0xFF) if k == 'aircraft' else '')
            rows.append(row)
cols = ['file','line','host_time','host_mono','dongle_us','tuned_ch','seg','marker','rssi','raw_len','ok','reason','align_bits','kind','id','field9_11','table','thr','steer','fec_corrected','inner_ok','sum_ok','second_copy_bits','plaintext','coded']
w = csv.DictWriter(open('packets.csv', 'w', newline=''), fieldnames=cols); w.writeheader()
for r in rows: w.writerow({c: r.get(c, '') for c in cols})
print(len(rows), 'records')
