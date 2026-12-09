"""Enumerate each low-16 master and all 64 serial receiver numbers."""
import sys,csv
import numpy as np
from models import suffix
ids=np.arange(65536,dtype='i4')
a,z=ids>>8,ids&255
rows=((a+z)&255)%5
crc=suffix(a,0,z)
w=csv.writer(sys.stdout)
w.writerow(['master_low16','unique_id','unique_addr','unique_suffix','row0','row1','row2','row3','row4','carry'])
# All windows have 64 distinct IDs, and the address embeds the ID.
for start in range(65536):
    group=(start+np.arange(64))&65535
    w.writerow([start,64,64,len(np.unique(crc[group])),*np.bincount(rows[group],minlength=5),sum((a[group]+z[group])>255)])
