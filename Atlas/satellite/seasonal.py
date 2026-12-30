"""Read pre-graded, registered Sentinel-2 blocks (10 m, British National Grid).

All arguments are BNG metres. Returned arrays start at the southern row.
Cache is independent of field processing. See composite.py for production.
Contains modified Copernicus Sentinel data 2023, 2024 and 2025.
"""
from pathlib import Path
import numpy as np
import cv2
import rasterio as rio
from rasterio.windows import Window

SIZE=12000
ANCHOR=(460000,91800)
HALO=200

def _ramp(a,lo,hi):
    u=np.clip((a-lo)/(hi-lo),0,1)
    return u*u*(3.-2.*u)

def _grade(r):
    lum=r[:,:,0]*.29+r[:,:,1]*.58+r[:,:,2]*.13
    neutral=np.dstack([lum*.977,lum*1.01,lum*.91])
    strength=.138+.23*_ramp(r[:,:,0]-r[:,:,1],8,62)+.096*_ramp(r[:,:,1]-r[:,:,0],16,58)
    value=r+(neutral-r)*strength[:,:,None]
    return value-(.24*np.maximum(0.,lum-155.))[:,:,None]

def blend(summer, spring, confidence, field_fraction):
    """Return two uint8 RGB arrays, restricting seasonal colour to crops.
    Supply summer after applying mapped road/woodland/settlement colours.
    field_fraction is float 0..1 coverage by eligible fields per 10 m cell.
    The field blend needs a border of at least 50 m for seam-free results.
    """
    s=summer.astype('f4',copy=False)
    foot=np.asarray(field_fraction,dtype='f4')
    extended=cv2.dilate(foot,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(5,5)))
    growth=cv2.GaussianBlur(extended,(7,7),.63)
    hedge=_ramp(s[:,:,1],58,86)
    paving=1.-_ramp(s.max(axis=2)-s.min(axis=2),7,21)
    w=(confidence*np.clip(growth,0,1)*hedge*(1.-paving*.9))[:,:,None]
    def mix(v):return np.uint8(np.clip(s+w*(v-s),0,255))
    return mix(_grade(s)),mix(spring)

class Seasonal:
    def __init__(self,root):
        self.directory=Path(root)/'blocks'
    def path(self,e,n):
        return self.directory/f'{e}_{n}.tif'
    def read(self,x,y,width,height):
        """Read summer RGB, spring RGB, and cloud confidence in range 0..1."""
        if any(i%10 for i in (x,y,width,height)) or min(width,height)<=0:
            raise ValueError('Expected 10 m aligned BNG bounds')
        def block(v,a):return int(a+(v-a)//SIZE*SIZE)
        def read(e,n,l,b,r,t):
            window=Window((l-e+HALO)//10,(n+SIZE+HALO-t)//10,(r-l)//10,(t-b)//10)
            path=self.path(e,n)
            if not path.is_file():raise FileNotFoundError(path)
            with rio.open(path) as src:
                return src.read(window=window).transpose(1,2,0)[::-1]
        x,y,width,height=map(int,(x,y,width,height))
        r,t=x+width,y+height
        e=block(x+width//2,ANCHOR[0]);n=block(y+height//2,ANCHOR[1])
        if e-HALO<=x and r<=e+SIZE+HALO and n-HALO<=y and t<=n+SIZE+HALO:
            pix=read(e,n,x,y,r,t)
        else:
            pix=np.empty((height//10,width//10,7),'u1')
            for n in range(block(y,ANCHOR[1]),t,SIZE):
                for e in range(block(x,ANCHOR[0]),r,SIZE):
                    l,b,u,v=max(e,x),max(n,y),min(e+SIZE,r),min(n+SIZE,t)
                    pix[(b-y)//10:(v-y)//10,(l-x)//10:(u-x)//10]=read(e,n,l,b,u,v)
        return pix[:,:,:3].copy(),pix[:,:,3:6].copy(),pix[:,:,6].astype('f4')*(1./255.)
    blend=staticmethod(blend)
