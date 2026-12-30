"""Area transfer of the Scottish nominal 1 m scenes onto the BNG grid.

The ground and return sources use the true cell edges in their affine.
On some Phase 1 scenes GDAL's treatment at a window edge effectively
normalised a <1 mm strip of valid ground to a full cell. The sample then
depended on which 2400 m window read the same BNG location. Use separable
exact 1-D overlap weights expressed in absolute coordinates for these
near-aligned rasters. Do not extrapolate across the edge of a survey.
"""
import numpy as np
from rasterio.windows import Window
from elevation.heights import valid

def adjusted(d):
    return (max(abs(v-1.) for v in d.res)<.0001 and
           0<max(abs(v-round(v))for v in d.bounds)<.16 and
           d.transform.b==d.transform.d==0 and d.transform.e<0)

def axis(first,count,start,stride,src):
    # The central source pixel has index a. At these offsets either
    # neighbour can overlap, depending on which end of the tile is read.
    at=first+np.arange(count,dtype='i8')
    a=at-round(start)
    u=start+a*stride
    low=np.maximum(0.,u-at)
    high=np.maximum(0.,at+1-(u+stride))
    weight=np.array([low,1.-low-high,high],dtype='f4')
    if weight[1].min()<.76:raise ValueError('misregistered input')
    return weight

def project(d,x,y,n):
    l,b,r,t=d.bounds
    i,j=max(x,round(l)),max(y,round(b))
    w,h=min(x+n,round(r))-i,min(y+n,round(t))-j
    dst=np.full((n,n),np.nan,'f4')
    if min(w,h)<=0:return dst
    start=i-round(l);bottom=j-round(b)
    ii=max(start-1,0);jj=max(bottom-1,0)
    end=min(d.width,start+w+1);top=min(d.height,bottom+h+1)
    vals=d.read(1,window=Window(ii,d.height-top,end-ii,top-jj),masked=True,out_dtype='float32')
    chip=vals.filled(np.nan)[::-1]
    z=np.zeros((h+2,w+2),'f4')
    known=np.zeros_like(z)
    xp=ii-start+1;yp=jj-bottom+1
    sl=np.s_[yp:yp+chip.shape[0],xp:xp+chip.shape[1]]
    ok=valid(chip)
    z[sl]=np.where(ok,chip,0.);known[sl]=ok
    ew=axis(i,w,l,d.res[0],d.width)
    ns=axis(j,h,b,d.res[1],d.height)
    def blend(ch):
        a=ch[:,:w]*ew[0]+ch[:,1:w+1]*ew[1]+ch[:,2:]*ew[2]
        return a[:h]*ns[0,:,None]+a[1:h+1]*ns[1,:,None]+a[2:]*ns[2,:,None]
    weights=blend(known)
    np.divide(blend(z),weights,out=dst[j-y:j-y+h,i-x:i-x+w],where=weights>=.5)
    return dst


def half_grid(bounds,res):
    """A half-metre product clipped halfway through a national grid square."""
    return (all(abs(step-.5)<1e-9 for step in res) and
            all(abs(2*t-round(2*t))<1.e-6 for t in bounds) and
            any(round(2*t)%2 for t in bounds))

def clipped(d,x,y,n):
    # The overview of an odd-sized TIFF has a different effective scale.
    # Neither a boundless read nor the choice of overview can determine
    # which four samples belong to a one-metre square. Read native pixels
    # and include partial cells only when at least half has been measured.
    assert half_grid(d.bounds,d.res) and not d.transform.b and not d.transform.d
    assert d.transform.e<0 and d.transform.a>0 and int(x)==x and int(y)==y
    dst=np.full((n,n),np.nan,'f4')
    X,Y=int(2*x),int(2*y)
    l,b,r,t=map(lambda v:round(2*v),d.bounds)
    i=max(X,l);j=max(Y,b);u=min(X+2*n,r);v=min(Y+2*n,t)
    if i>=u or j>=v:return dst
    data=d.read(1,window=Window(i-l,t-v,u-i,v-j),masked=True,out_dtype='float32')
    chip=data.filled(np.nan)[::-1]
    # Align this buffered piece with absolute even X and Y before summing.
    cols=(u+1)//2-i//2;rows=(v+1)//2-j//2
    raw=np.full((rows*2,cols*2),np.nan,'f4')
    raw[j%2:j%2+v-j,i%2:i%2+u-i]=chip
    a=raw.reshape(rows,2,cols,2)
    ok=valid(a)
    count=ok.sum((1,3))
    sums=np.where(ok,a,0.).sum((1,3),dtype='f8')
    p=(i-X)//2;q=(j-Y)//2
    np.divide(sums,count,where=count>=2,out=dst[q:q+rows,p:p+cols])
    return dst

