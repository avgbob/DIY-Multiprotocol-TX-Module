"""CRC equivalence via the zero vector and all 24 basis vectors (affine GF(2))."""
import csv,itertools,sys
import numpy as np
from models import IDS,crc_table
rev=np.array([int(f'{i:08b}'[::-1],2) for i in range(256)])
want=np.array([20,253,212,127])
points=IDS+[(0,0,0)]+[tuple((1<<(j%8)) if i==j//8 else 0 for i in range(3)) for j in range(24)]
a,m,z=np.array(points).T
w=csv.writer(sys.stdout);w.writerow(['poly','refin','refout','layout','middle','xorout_at_init0','rx03','equivalence_signature'])
layouts={'logical':[85,'a','m','z'],'id':['a','m','z'],'A0':[160,9,11,129,0,'a','m','z'],'A1':[161,0,0,0,0,'a','m','z'],'reverse':['z','m','a',85],'outer':['a','z'],'middleLast':['a','z','m']}
for poly in range(1,256,2):
    table=crc_table(poly)
    for rin,rout in itertools.product(range(2),repeat=2):
        for name,layout in layouts.items():
            for mname,mid in [('full',m),('lo',m&15),('hi',m&240),('zero',m&0),('rev',rev[m])]:
                reg=0
                for field in layout:
                    v={'a':a,'m':mid,'z':z}.get(field,field)
                    reg=table[reg^(rev[v] if rin else v)]
                if rout: reg=rev[reg]
                correction=int(reg[0])^int(want[0])
                reg=reg^correction
                if np.array_equal(reg[:4],want):
                    w.writerow([hex(poly),rin,rout,name,mname,correction,reg[4],reg[5:].astype('u1').tobytes().hex()])
