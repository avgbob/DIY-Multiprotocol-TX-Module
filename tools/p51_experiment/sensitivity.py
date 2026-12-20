"""Conditional enumeration, receiver countermodels and clock sensitivity.
Called by compare.py with decoded session anchors, never a probability model.
"""
from math import ceil, floor
from itertools import groupby
from pathlib import Path

def ranges(values):
    result=[]
    for _,items in groupby(enumerate(sorted(values)),lambda p:p[1]-p[0]):
        g=[v for _,v in items]
        result.append(str(g[0]) if len(g)==1 else f'{g[0]}-{g[-1]}')
    return ','.join(result) or 'none'

def possible(session,limits,phase=True,pid=True):
    # m includes the first recorded A1. j counts complete control intervals
    # from first control up to the observed frame, excluding that frame.
    gap,seq,pid_change,minimum,max_prefix=session
    blo,bhi,flo,fhi=limits
    counts=set()
    for m in range(minimum,1+gap//blo):
        lo=max(0,ceil((gap-m*bhi)/fhi))
        hi=floor((gap-m*blo)/flo)
        if phase:
            j=lo+(seq-lo)%120
            if pid and (j+m-pid_change)%4:continue
        elif pid:
            j=lo+(pid_change-m-lo)%4
        else:j=lo
        if j<=hi:
            counts.update(range(m,m+max_prefix+1))
    return counts

def counts(anchors,folder):
    cases=[('wide-free',(15000,16800,3800,4150),False,False),
           ('sensitivity-free',(15900,15940,3976,3985),False,False),
           ('sensitivity-phase',(15900,15940,3976,3985),True,False),
           ('sensitivity-phase-pid',(15900,15940,3976,3985),True,True),
           ('tight-phase-pid',(15900,15940,3979,3982),True,True)]
    lines=[]
    for name,limits,phase,pid in cases:
        a,b=[possible(session,limits,phase,pid) for session in anchors]
        for label,values in [('R1',a),('R2',b),('common',a&b)]:
            lines.append(f'{name} {label} {len(values)} {ranges(values)}')
            print(name,label,len(values),'first 12',sorted(values)[:12],'10/14',10 in values,14 in values)
    (folder/'counts.txt').write_text('\n'.join(lines)+'\n')

def drift(clocks):
    for run,(bind,rate) in enumerate(clocks,1):
        for name,base,cycle in [('V13+SH',15910,31760),('prototype',15917,31848),('revised',15917,31840)]:
            err=cycle*bind/base-8*rate
            print('drift R',run,name,'observed-clock us',*[round(n*err,1) for n in (1,10,100,1000)])
            print('raw nominal us',*[round(n*(cycle-8*rate),1) for n in (1,10,100,1000)])
            for reset in (1,10,100,None):
                # Reset only on an in-window same-cycle hit. Skip attempted
                # corrections when outside tolerance. No modulo reacquisition.
                age=miss=0
                for n in range(1,1001):
                    age+=1
                    if abs(err*age)>250:miss+=1
                    elif reset and n%reset==0:age=0
                print('reset',reset,'missed boundaries at 250 us',miss)

def acquisition():
    # All times relative to ACK-eliciting A0. P51 alternatives differ only in count.
    choices={'V13':(1300,14,15910,7940,3970),
             'SH':(47730,14,15910,7940,3970),
             'C10':(47751,10,15917,7960,3973),
             'C14':(47751,14,15917,7960,3973)}
    for name,(a1,n,b,pair,first) in choices.items():
        begin=a1+n*b
        print(name,'A1/last/control',a1,begin-b,begin)
        # How many consecutive confirmations arrive in the expected slots?
        aligned=sum(abs(a1+i*b-(3+i)*15917)<=250 for i in range(n))
        print('aligned A1',aligned,'at least 10/11/14',[aligned>=threshold for threshold in (10,11,14)])
        for expected in (10,14):
            rx=(expected+3)*15917
            def hits(width,rot):
                return sum(any(abs(begin+(i//2)*pair+(i%2)*first-
                                   (rx+(j//2)*7960+(j%2)*3973))<=width and
                               (i//2+rot)%4==j//2%4 for j in range(32))
                           for i in range(32))
            print('receiver',expected,'250 us hits by rotation',[hits(250,r) for r in range(4)],
                  '1000 us aligned',hits(1000,0))
            # Wait on first channel from the expected start, then synchronize.
            arrivals=[begin+(i//2)*pair+(i%2)*first-rx for i in range(64)
                      if i%8<2 and begin+(i//2)*pair+(i%2)*first>=rx]
            delay=min(arrivals)
            print('ch21 wait us',delay,'32/80 ms',delay<=32000,delay<=80000,
                  'index zero within 250 us',abs(begin-rx)<=250)
    for p in (0.5,0.9):
        from math import comb
        for threshold in (1,7,10,11,14):
            print('iid',p,'threshold',threshold,'10/14',
                  [round(sum(comb(n,k)*p**k*(1-p)**(n-k) for k in range(threshold,n+1)),6)
                   for n in (10,14)])
