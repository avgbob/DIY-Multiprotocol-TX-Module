"""Direction labels 0=October, 1=conditional December; two observations only."""
from itertools import product
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from rx03 import address
from hop_rows import row
ids=[(8,146),(8,177)]
def features(a,z):
    return (z&1,address(a,0,z)[-1]&1,(row(a,z)>>2)&1)
for bits in product(range(2),repeat=4):
    def predict(a,z):
        return (sum(x*y for x,y in zip(bits,(1,*features(a,z)))))%2
    if [predict(*i) for i in ids]==[0,1]:
        print(bits,'prediction at 0D 00 92:',predict(13,146))
