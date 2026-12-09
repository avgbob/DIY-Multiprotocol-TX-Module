"""Stock-driven scheduler replay. Run from repository root with the pinned October ZIP."""
import csv
import hashlib
import io
import itertools
import re
import sys
import zipfile
from collections import Counter
from pathlib import Path
from statistics import median
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from audit import PACKET, PIN, RX

ORDERS = [(12,27,42,57),(12,57,42,27)]
def emit(slot, order, edge=0, per_pair=False):
    """Phase zero is a first packet at order[0]. edge selects the counter increment."""
    pair=slot//2
    count=pair if per_pair else (pair-edge)//4
    return order[pair%4], (4*(count%15))+(slot%2), (1+slot)%4

def phase(ch,seq,order,edge):
    hop=order.index(ch)
    return ((seq//4+(hop<edge))*8+2*hop+seq%2)%120

def control(line):
    r=RX.fullmatch(line.strip())
    if not r:return None
    p=PACKET.fullmatch(r[3])
    if not p or p[1] is None or p[5]!='9' or p[4].strip() not in ('55 08 00 B1 FD','55 08 00 92 14'):return None
    if not re.fullmatch(r'[0-9A-F]{2}( [0-9A-F]{2}){8}',p[6]):return None
    seq=int(p[6][:2],16)&127
    if seq>57 or seq%4>1:return None
    return int(r[2]),seq,int(p[1]),int(r[1])

def replay(lines):
    result=Counter()
    prev=None
    for line in lines:
        cur=control(line)
        if cur and prev and cur[0]==prev[0]:
            ch,seq,pid,dt=cur
            n=round(dt/3977)
            if 1<=n<=16 and abs(dt-3977*n)<=160:
                result['eligible']+=1
                for label,pair in [('cycle',False),('driver',True)]:
                    # Align only the first observation; next sequence, PID and return to
                    # this channel are predictions. Same-channel projection is invariant
                    # to absolute channel, initial PID and hop rotation.
                    start=prev[1]%2
                    before=emit(start,ORDERS[0],per_pair=pair)
                    after=emit(start+n,ORDERS[0],per_pair=pair)
                    predicted=(prev[1]+after[1]-before[1])%60
                    ok=(after[0]==before[0] and seq==predicted and pid==(prev[2]+n)%4)
                    result[label]+=ok
                    if ok and seq<prev[1] and label=='cycle':result['wrap']+=1
        prev=cur
    return result

def anchors(lines):
    out=[]
    dwell=0
    for i in range(1,len(lines)):
        if lines[i].startswith('Channel='):dwell+=1
        bad=re.fullmatch(r'RX:\s*(\d+)us C=(\d+) Bad CRC',lines[i-1].strip())
        cur=control(lines[i])
        if bad and cur and cur[0] in ORDERS[0] and cur[0]==int(bad[2]):
            ch,seq,pid,dt=cur
            out.append((i+1,dwell,int(bad[1])+dt,ch,seq,pid))
    return out

def main(path):
    data=Path(path).read_bytes()
    assert hashlib.sha256(data).hexdigest()==PIN
    with zipfile.ZipFile(io.BytesIO(data)) as z:
        total=Counter()
        for row in csv.DictReader(io.StringIO(z.read('capture_inventory.csv').decode())):
            if row['classification']=='raw-RX-capture':
                total.update(replay(z.read('original_uploads/'+row['filename']).decode('utf-8-sig').splitlines()))
        print("October same-dwell",dict(total))
        auto=z.read('original_uploads/Pasted text(20261002-023406).txt').decode()
        for ch,block in re.findall(r'Time between CH:24 and CH:(\d+)(.*?)(?=Time between CH:|Channel order:)',auto,re.S):
            lags=list(map(int,re.findall(r'Time:\s*(\d+)us',block)))
            print("October reference 24 to",ch,"n/min/median/max",len(lags),min(lags),median(lags),max(lags))
    lines=Path('docs/captures/2026-12-09/scan.txt').read_text().splitlines()
    print("December bind-file flight projection",dict(replay(Path("docs/captures/2026-12-09/bind.txt").read_text().splitlines())))
    dec=replay(lines)
    print("December scan same-dwell",dict(dec))
    # Literal stock scan starts at 12 with 90/91/94; then includes B8/B9 -> 81.
    # Calibrate one epoch against line 1 and use measured elapsed slots thereafter.
    slot=32
    assert emit(slot,ORDERS[0])==control(lines[0])[:3]
    for line in lines[1:20]:
        ch,seq,pid,dt=control(line)
        slot+=round(dt/3977)
        assert emit(slot,ORDERS[0])==(ch,seq,pid)
        assert emit(slot,ORDERS[1])==(ch,seq,pid)
    assert dec['cycle']>dec['driver'] and total['cycle']>total['driver']
    pts=anchors(lines)
    print("absolute-counter anchors (line,dwell,us,ch,seq,pid)")
    for pt in pts:print(*pt)
    # Calibrate using short SAME-DWELL anchor gaps. Exclude gross resets; no
    # cross-dwell delta contributes to calibration.
    rates=[]
    for x,y in itertools.pairwise(pts):
        dt=y[2]-x[2]
        n=round(dt/3977)
        if x[1]==y[1] and 0<n<1200 and n%120==(phase(y[3],y[4],ORDERS[0],0)-phase(x[3],x[4],ORDERS[0],0))%120:
            rates.append(dt/n)
    # Check whether the two closest-period assumptions change any bridge rounding.
    period=median(rates)
    print("same-dwell anchor period estimates",len(rates),min(rates),period,max(rates))
    print("Conditional bridges: line pair, ch pair, elapsed us, rounded slots, residual slots, observed mod120")
    bridges=[]
    for x,y in itertools.pairwise(pts):
        if x[3]==y[3]:continue
        dt=y[2]-x[2];n=round(dt/period);bridges.append((x,y,n))
        print(x[0],y[0],x[3],y[3],dt,n,round(dt/period-n,3),n%120, 'range',round(dt/max(rates)),round(dt/min(rates)))
    for order in ORDERS:
        for edge in range(4):
            pred=[(phase(y[3],y[4],order,edge)-phase(x[3],x[4],order,edge))%120 for x,y,n in bridges]
            print("order",order,"counter ticks at",order[edge],"predictions",pred,
                  "conditional matches",sum(v==n%120 for v,(_,_,n) in zip(pred,bridges)))
    for x,y in itertools.pairwise(pts):
        if x[3]==y[3] and y[2]-x[2]>5000000:
            n=round((y[2]-x[2])/period)
            predicted=(phase(y[3],y[4],ORDERS[0],0)-phase(x[3],x[4],ORDERS[0],0))%120
            print("long same-channel continuity check",x[0],y[0],n%120,predicted)
    # Predicate independent of sequence comparisons: PID layout across all on-row records.
    for order in ORDERS+[(12,42,27,57)]:
        kept=[p for l in lines if (p:=control(l)) and p[0] in order]
        matches=sum(emit(2*order.index(ch)+seq%2,order)[2]==pid for ch,seq,pid,dt in kept)
        print("PID projection",order,matches,len(kept))
if __name__=='__main__':main(sys.argv[1])
