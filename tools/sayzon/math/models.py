"""Enumerate a defined hypothesis family. Optional --tables writes reproducible full maps."""
import argparse
import csv
import hashlib
import itertools
from collections import Counter
from pathlib import Path
import numpy as np

IDS = [(8,0,146),(8,0,177),(13,0,146),(9,0,146),(8,1,146)]
TARGET = [4,0,4,0]
def crc_table(p):
    t = np.arange(256, dtype=np.int32)
    for _ in range(8):
        t = ((t << 1) ^ ((t >> 7)*p)) & 255
    return t
T = crc_table(7)
def suffix(a,m,z):
    return T[T[T[T[85]^a]^m]^z]

def candidates():
    for a,b,c,d in itertools.product(range(5),repeat=4):
        yield f"({a}*a+{b}*m+{c}*z+{d})%5", lambda x,y,z,a=a,b=b,c=c,d=d:a*x+b*y+c*z+d
    transforms = {
        'a+z':lambda a,m,z:a+z,'a+m+z':lambda a,m,z:a+m+z,
        'BE16':lambda a,m,z:256*a+z,'BE24':lambda a,m,z:65536*a+256*m+z,
        'LE24':lambda a,m,z:65536*z+256*m+a,
        'wrap8(a+z)':lambda a,m,z:(a+z)&255,
        'wrap8(a+m+z)':lambda a,m,z:(a+m+z)&255,
        'a+m+z-carry(a,z)':lambda a,m,z:a+m+z-(a+z>255),
        'a+m+z-bothHigh':lambda a,m,z:a+m+z-((a>=128)&(z>=128)),
        'xor16':lambda a,m,z:a^z,'xor24':lambda a,m,z:a^m^z,
        'addr_sum':lambda a,m,z:85+a+m+z+suffix(a,m,z),
        'addr_xor':lambda a,m,z:85^a^m^z^suffix(a,m,z),
        'addr_crc':suffix,'crc_full_codeword':lambda a,m,z:T[suffix(a,m,z)^suffix(a,m,z)],
        'crc_index_high3':lambda a,m,z:suffix(a,m,z)>>5,
        'crc_index_low3':lambda a,m,z:suffix(a,m,z)&7,
        'LCG_high':lambda a,m,z:((((65536*a+256*m+z).astype(np.int64)*1664525+1013904223)&0xffffffff)>>16),
        'lookup_low3':lambda a,m,z:np.array([0,1,2,3,4,0,1,2])[(a+m+z)&7],
    }
    for mask in [1,3,15,127,128,255]:
        transforms[f'a+z+(m&{mask})']=lambda a,m,z,k=mask:a+z+(m&k)
        transforms[f'(a&{mask})+(z&{mask})']=lambda a,m,z,k=mask:(a&k)+(z&k)
    for n in range(1,8):
        transforms[f'a+z+rol8(m,{n})']=lambda a,m,z,n=n:a+z+(((m<<n)|(m>>(8-n)))&255)
        transforms[f'a+z+(m>>{n})']=lambda a,m,z,n=n:a+z+(m>>n)
    for name,fn in transforms.items():
        yield name,fn
    for b in range(5):
        yield f'wrap8(a+z)+{b}*m',lambda a,m,z,b=b:((a+z)&255)+b*m

def main():
    cli=argparse.ArgumentParser()
    cli.add_argument('directory',type=Path)
    cli.add_argument('--tables',action='store_true')
    args=cli.parse_args()
    args.directory.mkdir(exist_ok=True,parents=True)
    probes=np.array(IDS).T
    names={}
    records=[]
    # Identity index = (a << 16) | (m << 8) | z. One uint8 row per index.
    for name,fn in candidates():
        preds=(fn(*probes)%5).tolist()
        record=dict(formula=name,positive_rows=str(preds[:4]),rx03=preds[4],fits=preds[:4]==TARGET)
        records.append(record)
        if not record['fits']: continue
        digest=hashlib.sha256()
        disagreements=0
        table=np.empty(1<<24,np.uint8) if args.tables else None
        for first in range(0,256,8):
            a,m,z=np.ogrid[first:first+8,0:256,0:256]
            a,m,z=a.astype('i4'),m.astype('i4'),z.astype('i4')
            vals=np.broadcast_to(fn(a,m,z)%5,(8,256,256)).astype('u1')
            digest.update(vals.tobytes())
            disagreements+=int(np.count_nonzero(vals!=(((a+z)&255)%5)))
            if table is not None: table[first<<16:(first+8)<<16]=vals.ravel()
        key=digest.hexdigest()
        if key not in names and table is not None: np.savez_compressed(args.directory/(key+'.npz'),row=table)
        record.update(full_map_sha256=key,disagreements=disagreements,equivalent_to=names.setdefault(key,name))
    with (args.directory/'models.csv').open('w') as f:
        w=csv.DictWriter(f,fieldnames=list(dict.fromkeys(k for r in records for k in r)))
        w.writeheader();w.writerows(records)
    distinct=[r for r in records if r.get('equivalent_to')==r['formula']]
    print(len(records),sum(r['fits'] for r in records),len(distinct),sorted(Counter(r['rx03'] for r in distinct).items()))
if __name__=='__main__':main()
