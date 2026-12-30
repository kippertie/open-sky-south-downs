"""Composite L2A true colour, weighting cloud distance, season and granule edges."""
from pathlib import Path
import numpy as np, cv2,sys,json
from collections import Counter
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'satellite'))
from composite import apply,SUM_LUT
root,tmp=map(Path,sys.argv[1:3])
catalogue=Path(__file__).with_name('selected.txt')
order=Counter()
# Complementary scenes contribute mainly at cloud edges.
data=np.zeros((25000,17500,4),np.float32)
for i,n in enumerate(catalogue.read_text().split()):
    order[n[4:9]]+=1
    f=root/(n+'.png')
    if not f.exists():print('missing',n);continue
    x,y,u,v=json.loads(f.with_suffix('.json').read_text())
    img=cv2.imread(str(f),-1)
    q=img[:,:,3].astype('f4')/255
    edge=cv2.distanceTransform((q>0).astype('u1'),cv2.DIST_L2,3)
    q*=.055+.945*np.minimum(edge/55,1)
    m=int(n[14:16])
    q*=.23**(order[n[4:9]]-1) * {4:.33,5:.6,6:.9,7:1,8:.85,9:.67}.get(m,.3)
    out=data[y:v,x:u]
    out[:,:,3]+=q
    out[:,:,:3]+=q[:,:,None]*apply(img[:,:,:3],SUM_LUT)
    if i%10==0:print(i,n,flush=True)
out=np.memmap(tmp/'summer.rgba','u1','w+',shape=data.shape)
for j in range(0,25000,500):
    a=data[j:j+500]
    w=a[:,:,3:4]
    out[j:j+500,:,:3]=np.clip(a[:,:,:3]/np.maximum(w,1e-12)+.5,0,255)
    out[j:j+500,:,3]=np.minimum(w[:,:,0]*2e6,255)
out.flush()
