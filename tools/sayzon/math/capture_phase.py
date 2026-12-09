"""Compare first-of-pair recurrences within uninterrupted same-channel records."""
import csv,sys
from pathlib import Path
from collections import Counter
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from audit import RX,PACKET
headers=['set','channel','slots','sequence_delta_mod60','pid_delta_mod4','count']
counts=Counter()
observations=Counter()
transitions={}
def series(label,rows):
    prev=None
    elapsed=0
    previous=None
    for line,ch,us,pid,addr,payload in rows:
        kind=(payload[:1].hex() if len(payload) in (6,8) else
              ('ctrl' if len(payload)==9 else ('empty' if not payload else payload.hex())))
        if previous and line==previous[0]+1 and ch==previous[1] and addr and previous[2]:
            transitions.setdefault((label,ch,previous[3],kind),[]).append(us)
        previous=(line,ch,addr,kind)
        if addr in ('55 08 00 92 14','55 08 00 B1 FD') and len(payload) in (0,1,9):
            kind = ('first' if payload[0]%2==0 else 'second') if len(payload)==9 else (payload.hex() or 'empty')
            observations[label,ch,kind,pid]+=1
        if addr not in ('55 08 00 92 14','55 08 00 B1 FD') or len(payload)!=9:
            prev=None
            continue
        seq=payload[0]&127
        if seq%4 not in (0,1) or seq>57:
            prev=None
            continue
        if prev and (line!=lastline+1 or ch!=prev[0]):prev=None
        lastline=line
        if prev: elapsed+=us
        if seq%4==1:continue
        if prev:
            n=round(elapsed/3977)
            if 1<=n<=16 and abs(elapsed-3977*n)<=160:
                counts[label,ch,n,(seq-prev[1])%60,(pid-prev[2])%4]+=1
        prev=(ch,seq,pid)
        elapsed=0
def oct_rows(reader):
    for r in reader:
        yield int(r['line']), int(r['channel'] or -1),int(r['interval_us'] or 0),int(r['pid'] or 0),(r['address'] if r['classification']=='enhanced' else ''),bytes.fromhex(r['payload']) if r['classification']=='enhanced' else b''
import itertools
with open(sys.argv[1]) as f:
    for fname,g in itertools.groupby(csv.DictReader(f),key=lambda r:r['file']):
        series('October',oct_rows(g))
def dec_rows(f):
    for i,line in enumerate(f,1):
        rx=RX.fullmatch(line.strip())
        pkt=PACKET.fullmatch(rx[3]) if rx else None
        if rx and pkt and pkt[1] is not None:
            yield i,int(rx[2]),int(rx[1]),int(pkt[1]),pkt[4].strip(),bytes.fromhex(pkt[6])
        else:yield i,0,0,0,'',b''
for p in Path('docs/captures/2026-12-09').glob('*.txt'):
    with p.open() as f: series(p.stem,dec_rows(f))
w=csv.writer(sys.stdout);w.writerow(headers)
for k,v in sorted(counts.items()):w.writerow([*k,v])

if len(sys.argv)>2:
    with open(sys.argv[2],'w') as f:
        w=csv.writer(f);w.writerow(['set','channel','kind','pid','count'])
        for k,v in sorted(observations.items()):w.writerow([*k,v])

if len(sys.argv)>3:
    from statistics import median
    with open(sys.argv[3],'w') as f:
        w=csv.writer(f);w.writerow(['set','channel','from','to','n','min_us','median_us','max_us'])
        for key,lags in sorted(transitions.items()):
            w.writerow([*key,len(lags),min(lags),median(lags),max(lags)])
