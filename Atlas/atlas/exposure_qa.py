"""Check the terrain control seams and CRC, using the exact pixel apron."""
from .exposure import *
from collections import Counter
def metrics(d,complete=True):
    top={};right={}
    bins=np.zeros((2,256),'i8')
    pages=list(d.glob('*.fell'))
    keys={tuple(map(int,f.stem.split('_')))for f in pages}
    assert keys<=ALL
    if complete:assert keys==ALL
    edges=0;points=0;bad=[]
    for x,y in sorted(keys,key=lambda t:(t[1],t[0])):
        q=check(d/(name(x,y)+'.fell'),x,y)
        assert q[:,:,1].max()<=243
        for a,b in [(right.pop((x,y),None),q[:,:8]),(top.pop((x,y),None),q[:8])]:
            if a is None:continue
            diff=np.abs(a.astype('i2')-b)
            for i in range(2):bins[i]+=np.bincount(diff[:,:,i].ravel(),minlength=256)
            edges+=1;points+=diff.size//2
            bad.append([round(float(diff[:,:,1].mean()),3),x,y])
        if (x+12000,y)in keys:right[x+12000,y]=q[:,-8:].copy()
        if (x,y+12000)in keys:top[x,y+12000]=q[-8:].copy()
    assert not right and not top
    stats=dict(files=len(keys),bytes=sum(t.stat().st_size for t in pages),edges=edges,points=points,
               mean=(bins@np.arange(256)/points).tolist(),peak=np.where(bins>0,np.arange(256),0).max(1).tolist(),
               above16=bins[:,17:].sum(1).tolist(),worst=sorted(bad,reverse=True)[:4])
    stamp(stats)
    if complete:write(SRC/'metrics/fells.json',json.dumps(stats).encode())
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true')
    a=p.parse_args()
    metrics((M.parent/'patch'if a.trial else M)/'Surface',not a.trial)

