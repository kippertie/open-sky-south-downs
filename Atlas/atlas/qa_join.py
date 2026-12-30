"""Audit 10 m node edges and seasonal colour gutters between national blocks."""
from pathlib import Path
import argparse,os,sys
import numpy as np, rasterio as rio
from terrain import areas,original,legacy,SRC,OLD,BACK,OUT,N,name
def audit(root,photo):
    def locate(k):
        if photo:
            where=root if k in areas else BACK/'satellite/blocks'
            return where/(name(*k)+'.tif')
        return (root if k in areas else OLD/'XC')/(name(*k)+'.dtm')
    def side(f,dim,rear,is_old):
        if photo:
            i=1200 if rear else 0
            with rio.open(f)as d:
                return (d.read(window=rio.windows.Window(i,20,40,1200)).transpose(2,0,1)if dim==0
                        else d.read(window=rio.windows.Window(20,1200-i,1200,40))[:,::-1].transpose(1,0,2))
        z=np.memmap(f,dtype='<i2',mode='r',shape=(1201,1201))
        return z[:,int(rear)*1200] if dim==0 else z[int(rear)*1200,:]
    n=0;diff=0;worst=0;bad=0;small=0
    q=areas|(original if photo else legacy)
    for p in sorted(q):
        x,y=p
        for axis,r in enumerate(((x+N,y),(x,y+N))):
            if r not in q or (p in legacy and r in legacy):continue
            a,b=locate(p),locate(r)
            if not a.is_file()or not b.is_file():continue
            u,v=side(a,axis,True,p in legacy),side(b,axis,False,r in legacy)
            if photo and (p in legacy or r in legacy):
                # Trusted inner 40 m only. The outer part is intentionally
                # feathered across the independent seasons.
                u,v=u[16:24],v[16:24]
            d=np.abs(u.astype('i4')-v);n+=1
            if d.any():
                err=int(np.count_nonzero(d));mx=int(d.max())
                worst=max(mx,worst);diff+=err
                if photo and mx<=1:small+=1
                else:
                    bad+=1
                    if bad<=18:print(p,r,'cells',err,'peak',mx,'mean',round(d.mean(),6))
    print('photo'if photo else 'height','checked',n,'worst',worst,'unequal',diff,'unit-only',small,'failures',bad)
    return bad
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--photos',type=Path,default=SRC/'satellite/blocks');p.add_argument('--heights',type=Path,default=OUT)
    a=p.parse_args()
    error=audit(a.heights,False)+audit(a.photos,True)
    if error:sys.exit(1)
