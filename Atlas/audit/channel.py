"""Compare the simulator's water fractions with the independent offshore mask.
Ignore pixels within 400 m of a coastline. Report anomalous areas in sq km.
"""
import json,sys
import numpy as np,cv2
from pathlib import Path
work=Path(__file__).resolve().parents[1]
XC=Path(sys.argv[1]) if len(sys.argv)>1 else work/'pack/XC'
cover=json.loads((work/'extent.json').read_bytes())
x0=min(e for e,n in cover)-18000
ymax=max(n+12000 for e,n in cover)+18000
h=cv2.imread(str(XC/'Water.png'),cv2.IMREAD_GRAYSCALE)
assert h.shape==(9600,10800)
mask=cv2.erode((h>220).astype('uint8'),np.ones((21,21),'uint8'))
count=0;sea=0;dry=0
for x,y in json.loads((work/'region.json').read_bytes()):
    f=XC/f'{x}_{y}.air'
    if not f.exists():continue
    count+=1
    j,i=(ymax-y-12000)//40,(x-x0)//40
    blue=cv2.resize(mask[j:j+300,i:i+300],(240,240),interpolation=cv2.INTER_NEAREST)[::-1].astype(bool)
    water=np.fromfile(f,'u1').reshape(240,240,4)[:,:,1]
    n=blue.sum()
    if not n:continue
    bad=blue&(water<128)
    sea+=n;dry+=bad.sum()
    if bad.sum()>=40:print(x,y,'offshore',round(n/400,2),'dry',round(bad.sum()/400,2),'km²')
print(count,'blocks,',round(sea/400,2),'sq km of open water sampled,',round(dry/400,2),'sq km dry.')
