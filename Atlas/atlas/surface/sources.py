"""Read the remote-sensing observations used by the painter. The full
gutter is evaluated from data, including outside the 12 km owner grid."""
import numpy as np,cv2,os,rasterio as rio
from ..terrain import SRC,BACK,HOME,OLD,path,intersects,rect,panes,cover,legacy,original,name,scottish,terrain50
from ..native import survey
from .format import STAGE
from functools import lru_cache
from contextlib import ExitStack
@lru_cache(1)
def scots():
    return [p for p in scottish()if p['dtm']['metre']<=1]
def imfile(x,y,trial=False):
    key=name(x,y)+'.tif'
    choices=[BACK/'satellite/blocks'/key]if (x,y)in original else [SRC/'satellite/blocks'/key]
    if trial:choices.extend([STAGE/'satellite/blocks'/key,BACK/'satellite/blocks'/key])
    return next((s for s in choices if s.is_file()),None)
def source(x,y,trial=False):
    file=imfile(x,y,trial)
    if file is None:raise FileNotFoundError((x,y,'seasonal'))
    with rio.open(file)as d:
        assert d.width==1240 and d.height==1240 and d.transform.c==x-200 and d.transform.f==y+12200,d.transform
        return np.ascontiguousarray(d.read([1,2,3]).transpose(1,2,0)[::-1])
class Observation(ExitStack):
    def __init__(self,x,y,trial=False):
        super().__init__()
        self.x=x;self.y=y
        self.colour=source(x,y,trial)
        # High frequency of the observation aids registration of boundaries.
        # Keep the low component for the shoulders of dark woods and shadows.
        a=self.colour.astype('f4')
        low=cv2.GaussianBlur(a,(9,9),1.35)
        self.late=np.uint8(np.clip(a+np.clip((a-low)*.265,-11,11),0,255))
        self.dsm=np.zeros((2480,2480),'u1')
        self.earth=np.full((2480,2480),np.nan,'f4')
        for i,j in panes(x,y):
            f=path(i,j)
            if not f.is_file():continue
            a=np.memmap(f,'<i2',mode='r',shape=(2,2400,2400))
            u=(i-x)//5+40;v=(j-y)//5+40
            l=max(0,u);r=min(2480,u+2400);b=max(0,v);t=min(2480,v+2400)
            raw=a[:,b-v:t-v,l-u:r-u]
            self.earth[b:t,l:r]=np.where(raw[0]>-32768,raw[0]*.05,np.nan)
            self.dsm[b:t,l:r]=np.where(raw[1]>-32768,np.clip(.25*raw[1]+1,1,254),0).astype('u1')
        def openat(k):return self.enter_context(rio.open(SRC/k))
        self.d=openat('ceh/dtm.tif');self.s=openat('ceh/dsm.tif')
        self.wal=[];self.sc=[]
        bounds=(x-200,y-200,x+12200,y+12200)
        if intersects(bounds,(164990,163990,356005,397010)):
            self.wal=[openat('wales/wales_'+k+'.tif')for k in ('dtm','dsm')]
        if y>510000:self.sc=[p for p in scots() if intersects(bounds,p['dtm']['bounds'])]
    def piece(self,p):
        n=p.n;m=p.step
        a=(np.arange(n,dtype='f4')+.5)*m
        u=a+p.w-self.x+200;v=a+p.s-self.y+200
        # Always resample from physical sample centres. A single remap per
        # channel avoids fractional-pixel shifts between resolution zones.
        def project(im,scale,method=cv2.INTER_LINEAR):
            i=np.broadcast_to(u/scale-.5,(n,n));j=np.broadcast_to((v/scale-.5)[:,None],(n,n))
            return cv2.remap(im,i,j,method,borderMode=cv2.BORDER_REPLICATE)
        rgb=project(self.late,10,cv2.INTER_CUBIC)
        ground=project(self.earth,5)
        coarse=project(self.dsm,5)
        c=cover(p.w,p.s,n,n,m)
        if not np.any(c) and not np.any(coarse):return None
        z,h=survey(p.w,p.s,3144,self.d,self.s,self.wal,self.sc)
        if m!=1:
            z=cv2.resize(z,(n,n),interpolation=cv2.INTER_AREA)
            ok=np.isfinite(h)
            if m==2:
                # Retain some of a thin hedge or a tree crown on the
                # outer colour layer without widening it by a full cell.
                h=.36*np.maximum.reduce([h[i::2,j::2]for i in (0,1)for j in(0,1)])+.64*cv2.resize(h,(n,n),interpolation=cv2.INTER_AREA)
            else:h=cv2.resize(h,(n,n),interpolation=cv2.INTER_AREA)
        fine=np.isfinite(h)
        returns=np.where(fine,np.clip(h*5+1.5,1,254),coarse).astype('u1')
        # Rain, woodland and isolated high returns in the satellite terrain
        # cannot by themselves be treated as measured tree tops.
        ground=np.where(np.isfinite(z),z,ground)
        p.earth=ground
        rock=np.nan_to_num(ground,nan=0.)
        slope=cv2.dilate(rock,None)-cv2.erode(rock,None)
        slope=np.clip((slope/m)*32,0,255).astype('u1')
        mask=cv2.medianBlur(returns,3)
        known=np.ascontiguousarray(c|(np.uint8(fine)<<3))
        return rgb,returns,mask,known,slope
