"""Check the full national tile set, coverage and seam gutters."""
import json,sys,hashlib,numpy as np,cv2
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
D=Path(sys.argv[1]);results=Path(sys.argv[2])
survey=set(map(tuple,json.loads((Path(__file__).resolve().parents[1]/'extent.json').read_text())))
idx=np.fromfile(D/'Index.bin','u1').reshape(85,54)
assert idx.sum()==1516 and idx.max()==1
assert cv2.imread(str(D/'Far.jpg')).shape==(10200,6480,3)
assert cv2.imread(str(D/'Water.png'),0).shape==(10200,6480)
c=np.memmap(D/'Cover.bin','u1','r',shape=(50000,17500))
def check(k):
 j,i=divmod(k,54)
 x=64000+12000*i;y=-4200+12000*j
 old=(x,y) in survey
 src=c[max(0,y//20):(y+12000)//20,x//40:(x+12000)//40]
 p=D/f'{x}_{y}.jpg'
 if not idx[j,i]:
    if not old:assert not src.any(),(x,y)
    assert not p.exists()
    return
 assert not old
 pic=cv2.imread(str(p))
 assert pic.shape==(604,604,3) and pic.mean()>2,(x,y)
 return (j,i),(pic[:4].copy(),pic[-4:].copy(),pic[:,:4].copy(),pic[:,-4:].copy())
with ThreadPoolExecutor(5) as pool:
 sides=dict(r for r in pool.map(check,range(idx.size)) if r)
gaps=[]
for (j,i),s in sides.items():
 for k,t,a,b in [(j,i+1,3,2),(j+1,i,0,1)]:
    if (k,t) in sides:
        gaps.append(float(cv2.absdiff(s[a],sides[k,t][b]).mean()))
assert max(gaps)<8,max(gaps)
info=dict(tiles=int(idx.sum()),survey=len(survey),adjacent_pairs=len(gaps),worst_mean_absolute_rgb=float(max(gaps)),mean_gutter_error=float(np.mean(gaps)))
if len(sys.argv)>3:
 stats=np.load(sys.argv[3])
 count,holes=stats.sum(axis=(0,1)).tolist()
 info.update(non_sea_cells=count,filled=holes,image_percent=(1-holes/count)*100)
print(info)
results.write_text(json.dumps(info,indent=2)+'\n')
