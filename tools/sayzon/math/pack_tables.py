"""Lossless lookup: rows[index[model,a,m],z]. Input from models.py --tables."""
import argparse
from pathlib import Path
import numpy as np
import hashlib
p=argparse.ArgumentParser();p.add_argument('dir',type=Path);args=p.parse_args()
maps=sorted(args.dir.glob('?'*64+'.npz'))
lookup={}
indices=[]
for file in maps:
    table=np.load(file)['row'].reshape(-1,256)
    ids=[]
    for values in table:
        key=values.tobytes()
        if key not in lookup:lookup[key]=len(lookup)
        ids.append(lookup[key])
    indices.append(ids)
rows=np.frombuffer(b''.join(lookup),dtype='u1').reshape(-1,256)
index=np.array(indices,dtype='uint16').reshape(len(maps),256,256)
assert len(rows)<65536
for i,f in enumerate(maps):
    assert hashlib.sha256(rows[index[i]].tobytes()).hexdigest()==f.stem
np.savez_compressed(args.dir/'full_maps.npz',rows=rows,index=index,hashes=[f.stem for f in maps])
