"""Offline comparison. Run from tools/p51_experiment using the sibling lab."""
import csv, hashlib, itertools, json, statistics as st, subprocess, sys
from collections import Counter
from pathlib import Path
lab='../../../RC-Protocol-Lab'
duet='dc56677c30e2347521e3fee79bf53c3c4a317fd1:research/DUET_P51_20261220/'
beta='63c8ff0a5a84cc9e3244033c80766387421e1546:hopdiag-ng/tests/fixtures/c1_hw_20261219/'
def get(path):
    return subprocess.check_output(['git','-C',lab,'show',path])
# Check archived fields against original line bytes, without importing Duet.
bits=[1,1,1,0,0,0,1]
while len(bits)<256:bits.append(bits[-7]^bits[-3])
mask=int(''.join(map(str,bits)),2)
def decode(line):
    raw,t,c,h,*_=line.split()
    assert raw==b'@raw' and len(h)==64
    x=int(h,16)^mask
    n=x>>209&127
    end=206-8*n
    assert end>=16
    crc=65535
    for j in range(255,end-1,-1):
        crc=((crc<<1)&65535)^(0x1021 if (crc>>15)^(x>>j&1) else 0)
    assert crc^65535==x>>(end-16)&65535
    pay=bytes(int(f'{x>>(198-i*8)&255:08b}'[::-1],2) for i in range(n))
    return int(t),int(c),(x>>216).to_bytes(5,'little').hex(),x>>207&3,pay.hex(),x>>206&1

def load(name):
    rows=[json.loads(l) for l in get(duet+'original/data/timelines/'+name+'.events.jsonl').splitlines()]
    sums={s.split()[-1].split('/')[-1]:s.split()[0] for s in get(beta+name+'/SHA256SUMS.txt').decode().splitlines()}
    for cap,group in itertools.groupby(rows,key=lambda r:r['cap']):
        raw=get(beta+name+'/captures/'+cap+'.lines')
        assert hashlib.sha256(raw).hexdigest()==sums[cap+'.lines']
        lines=raw.splitlines()
        for r in group:
            *fields,r['noack']=decode(lines[r['line']])
            assert fields==[r[k] for k in ('t_dev','ch','addr','pid','payload')]
    return rows

timeline=list(csv.DictReader(open(sys.argv[1])))
assert len(timeline)==258
hops=[21,52,36,68]
def q(r):
    b=int(r['payload'][:2],16)
    return 2*(b&60)+(b&1)
def pos(r):
    return q(r)+2*hops.index(r['ch'])
def tm(r):return r['t_us']
def adjacent(rs):
    return ((x,y) for x,y in itertools.pairwise(rs) if x['cap']==y['cap'])

anchors=[]
clocks=[]
for run,name in enumerate(['P51-R1-20261220-100101','P51-R2-20261220-105630'],1):
    rows=load(name)
    print(name,len(rows),'verified events')
    tx=[r for r in rows if r['cls'] in ('A0','A1')]
    print('bind radio',Counter((r['ch'],r['addr'],r['payload'],r['noack']) for r in tx))
    a0=[tm(y)-tm(x) for x,y in adjacent(tx) if x['cls']==y['cls']=='A0' and 15000<tm(y)-tm(x)<16800]
    bind=st.median(a0)
    print('A0 intervals',len(a0),bind)
    if run==2:
        tail=[r for r in rows if r['cap']=='A048' and r['line']>=914]
        anchor=tm(tail[0])
        print('R2 from ACK-eliciting A0: slot, type, observed, expected, residual us')
        for r in tail:
            slot=round((tm(r)-anchor)/bind)
            pred=timeline[slot]
            if r['cls'] in ('A0','A1'):
                assert pred['payload']==r['payload'] and int(pred['pid_from_anchor'])==r['pid']
                print(slot,r['cls'],tm(r)-anchor,pred['time_us'],tm(r)-anchor-int(pred['time_us']))
            else:print(slot,'reply',r['payload'] or 'empty',tm(r)-anchor)
        print('STOCK_HANDSHAKE nominal slot errors vs R2 (us)',
              [(round((tm(r)-anchor)/bind),15910*round((tm(r)-anchor)/bind)-(tm(r)-anchor))
               for r in tail if r['cls'] in ('A0','A1')])
        assert [r['cls'] for r in tail[:5]]==['A0','BIND_EMPTY','A0','A0','A1']
        assert max(abs(tm(r)-anchor-int(timeline[round((tm(r)-anchor)/bind)]['time_us']))
                   for r in tail if r['cls'] in ('A0','A1'))<100
    op=[r for r in rows if r['cls']=='CTRL']
    print('observed control channels',Counter(r['ch'] for r in op))
    op=[r for r in op if r['ch'] in hops]
    assert all(r['addr']=='550800148f' for r in op)
    print('control NO_ACK',Counter(r['noack'] for r in op),'suffix',Counter(r['payload'][16:] for r in op))
    print('sequence values',sorted(set(int(r['payload'][:2],16)&127 for r in op)))
    print('PID minus inferred index mod 4',Counter((r['pid']-pos(r))%4 for r in op))
    throttle=[int(r['payload'][2:4],16) for r in op]
    print('throttle endpoints, counts',min(throttle),max(throttle),throttle.count(1),throttle.count(255))
    assert min(throttle)==1 and max(throttle)==255
    matches=sum(r['payload']==timeline[17]['payload'] and r['ch']==int(timeline[17]['channel']) for r in op)
    print('projected first control vector seen later on same channel',matches)
    assert matches>0
    first=op[0]
    last_bind=tx[-1]
    print('last visible bind TX, first visible control, separation',tm(last_bind),tm(first),tm(first)-tm(last_bind))
    print('first visible control',first['cap'],first['ch'],first['pid'],first['payload'],pos(first))
    # Fit period on ch21 only. Round only the number of complete 120-slot wraps.
    sweep=[r for r in op if int(r['cap'][1:])<=int(first['cap'][1:])+8]
    end=[r for r in sweep if r['cap']=='A056' and r['ch']==21][-1]
    delta=q(end)-q(first)
    slots=120*round(((tm(end)-tm(first))/3980-delta)/120)+delta
    rate=(tm(end)-tm(first))/slots
    offsets=Counter((r['ch'],(round((tm(r)-tm(first))/rate)+q(first)-q(r))%120) for r in sweep)
    scores=sorted([(sum(offsets[h,2*i] for i,h in enumerate(order)),order)
                   for order in itertools.permutations(hops) if order[0]==21],reverse=True)
    print('order scores',len(sweep),scores)
    assert list(scores[0][1])==hops and scores[0][0]>scores[1][0]
    print('flight fit, bind-normalized to V13, candidate',round(rate,4),round(rate*15910/bind,4),round(rate*15917/bind,4))
    print('ratio ppm excess vs V13',round(1e6*((rate/bind)/(3970/15910)-1)))
    for k in (1,7,8):
        dif=[tm(y)-tm(x) for x,y in adjacent(op) if x['ch']==y['ch'] and
             (pos(y)-pos(x))%120==k and abs(tm(y)-tm(x)-3980*k)<100]
        print('same channel slots',k,'n',len(dif),'median',st.median(dif))
    # Conditional extrapolation only. A missed A1 or phase reset changes this.
    a1=next(r for r in tx if r['cls']=='A1')
    gap=tm(first)-tm(a1)
    minimum=round((tm(last_bind)-tm(a1))/bind)+1
    prior=tx[tx.index(a1)-1]
    prefix=round((tm(a1)-tm(prior))/bind)-1
    assert (minimum,prefix)==((2,3) if run==1 else (10,0))
    anchors.append((gap,pos(first),(first['pid']-a1['pid'])%4,minimum,prefix))
    clocks.append((bind,rate))
    print('from first recorded A1, assuming uninterrupted PID and index zero at entry')
    for n in range(10 if run==2 else 2,35):
        if (a1['pid']+n+pos(first))%4!=first['pid']:continue
        j=120*round(((gap-n*bind)/rate-pos(first))/120)+pos(first)
        print('remaining A1 slots',n,'required average flight us',round((gap-n*bind)/j,4))
    # Check first three recorded cycles on ch21 against the candidate
    # re-indexed at first visible sequence. Other channels are not observed here.
    early=[r for r in op if r['cap']==first['cap'] and tm(r)-tm(first)<23.5*rate]
    for r in early:
        j=round((tm(r)-tm(first))/rate)
        row=timeline[17+pos(first)+j]
        print('visible +',j,'ch',r['ch'],'payload',r['payload'],'PID',r['pid'],
              'candidate',row['payload'],'time delta error',
              int(row['time_us'])-int(timeline[17+pos(first)]['time_us'])-(tm(r)-tm(first)))
        assert row['channel']==str(r['ch']) and row['payload'][:2]==r['payload'][:2]
        assert (r['pid']-first['pid'])%4==j%4
    assert len(early)>=4
    # Compare clock-free elapsed-cycle ratios under common recorder gain.
    for label,period,cycle in [('V13',15910,31760),('P51',15917,31840)]:
        print(label,'recorder-adjusted cycle error us',round(cycle*bind/period-8*rate,2))

import sensitivity
sensitivity.counts(anchors,Path(sys.argv[1]).parent)
sensitivity.acquisition()
sensitivity.drift(clocks)

# Stock transcript and hypothetical continuation kept in different columns.
with open(Path(sys.argv[1]).with_name('handoff.csv'),'w',newline='') as f:
    writer=csv.writer(f,lineterminator='\n')
    writer.writerow(['slot','candidate_us','candidate_channel','candidate_payload',
                     'candidate_pid_from_anchor','stock_tx_us','stock_tx_payload',
                     'stock_tx_pid','stock_reply_us','stock_reply','evidence'])
    for i,row in enumerate(timeline[:17+32]):
        matching=[r for r in tail if round((tm(r)-anchor)/bind)==i]
        txobs=next((r for r in matching if r['cls'] in ('A0','A1')),None)
        reply=next((r for r in matching if r['cls'] not in ('A0','A1')),None)
        label='observed TX' if txobs else 'inferred A1, observed reply' if reply else 'unobserved candidate projection'
        writer.writerow([i,*row.values(),tm(txobs)-anchor if txobs else '',
                         txobs['payload'] if txobs else '',txobs['pid'] if txobs else '',
                         tm(reply)-anchor if reply else '',(reply['payload'] or 'empty') if reply else '',label])
