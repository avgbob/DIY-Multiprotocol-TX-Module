"""Test simple same-position application-field relations on both stock A0 examples."""
from collections import Counter
from itertools import combinations
from functools import reduce
from operator import xor
import csv,sys
samples=[bytes.fromhex('a0 09 0b 81 00 08 00 '+z) for z in ['92','b1']]
w=csv.writer(sys.stdout); w.writerow(['field','operator','mask','both_match'])
for field in range(1,5):
    for mask in range(1,8):
        for name,func in [('sum',sum),('xor',lambda v:reduce(xor,v)),('neg_sum',lambda v:-sum(v)),('complement_xor',lambda v:~reduce(xor,v))]:
            passed=all((func([p[5+i] for i in range(3) if mask&(1<<i)])&255)==p[field] for p in samples)
            w.writerow([field,name,mask,int(passed)])
