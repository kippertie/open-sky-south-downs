"""Compare fitted and prior plans within identical limits.
Support is a sanity check against the same LiDAR, not independent validation.
"""
from .inspect import view,original,ROOT,DEST
from .relief import Surface
from .masses import *
from pathlib import Path
import sys,json,os,collections
def checks(seq,surface=None):
    n=collections.Counter()
    n['masses']=len(seq)
    if not seq:return n
    a=sh.polygons([p.corners()for p in seq])
    b=sh.area(a)
    x,y,r,l,w=np.array([(t.x,t.y,t.angle,t.l,t.w)for t in seq],'f8').T
    n['over24']=int((l>24).sum())
    n['domestic']=sum(t.use in(0,7)for t in seq)
    n['attached']=sum((t.flags&ATTACHED)!=0 for t in seq)
    n['wings']=sum((t.flags&ANNEX)!=0 for t in seq)
    n['long_domestic']=sum((t.use in (0,7)and t.l>24)for t in seq)
    n['domestic_roofs_m2']=int(sum(t.l*t.w for t in seq if t.use in (0,7)))
    ii,jj=sh.STRtree(a).query(a,predicate='intersects')
    s=(ii<jj)
    ii=ii[s];jj=jj[s]
    overlap=sh.area(sh.intersection(a[ii],a[jj]))
    n['area_m2']=int(b.sum())
    n['overlap_m2']=int(overlap.sum())
    n['serious_overlap']=int((overlap>.25*np.minimum(b[ii],b[jj])).sum())
    if surface and surface.grid is not None:
        # Regular interior cells only, no eaves or guard bands.
        u=l[:,None,None]*np.linspace(-.41,.41,19)[None,None,:]
        v=w[:,None,None]*np.linspace(-.39,.39,8)[None,:,None]
        c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
        u0=(x[:,None,None]+u*c-v*s-surface.x).astype('i4').clip(0,surface.side-1)
        v0=(y[:,None,None]+u*s+v*c-surface.y).astype('i4').clip(0,surface.side-1)
        tile=surface.grid[v0,u0]
        fine=(tile>0).mean((1,2))>.9
        n['paired']=int(fine.sum())
        missing=(tile>0)&(tile<=10)
        n['tested_m2']=int(b[fine].sum())
        n['unsupported_m2']=int(np.dot(b*fine,missing.mean((1,2))))
        n['unsupported_percent']=round(100*n['unsupported_m2']/max(1,n['tested_m2']),2)
        n['cross_gap']=int((fine&(l>12)&(missing[:,2:6,2:-2].mean(1).max(1)>.85)).sum())
    return dict(n)
def audit(x,y,dest=DEST,region=None):
    surface=Surface(x,y,True)
    result={}
    for name,raw in [('original',original(x,y)),('proposed',view(x,y,dest))]:
        seq=list(raw)
        if region:
            l,b,r,t=region
            seq=[q for q in seq if l<=q.x<r and b<=q.y<t]
        n=checks(seq,surface)
        print(x,y,name,json.dumps(n,default=int),flush=True)
        result[name]=n
    return result
if __name__=='__main__':
    dest=ROOT/'stage/Houses'
    out={}
    out['Corfe']=audit(388000,79800,dest,[395895,81780,396275,82130])
    for p in dest.glob('*.roof'):
        x,y=map(int,p.stem.split('_'))
        out[p.stem]=audit(x,y,dest)
    (ROOT/'logs/housing.audit.json').write_text(json.dumps(out,indent=1,default=int))
