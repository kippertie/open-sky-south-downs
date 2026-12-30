"""Large envelopes include open yards and joined sheds in many towns.

First recover unroofed ground in the interior of a mapped plan. Extract
individual clear spans, longest roof first. Where two wings of different
heights join, look for a step supported by most of the measured width.
Keep an uninterrupted roof on uniform industrial halls.
"""
from math import ceil,sin,cos,pi
import numpy as np,cv2
import shapely as sh
from .masses import Bay,normal

def largest(mask):
    # Each cell stores the length of its vertical run. The minimum over
    # k columns gives the tallest unobstructed k-column rectangle. A coarse
    # sweep and exact extension avoid O(width**2) on large sheds.
    ny,nx=mask.shape
    iy=np.arange(1,ny+1,dtype='i4')[:,None]
    n=np.ascontiguousarray(iy-np.maximum.accumulate(iy*(1-mask),axis=0),dtype='f4')
    best=0;box=None
    k=3
    while k<=nx:
        strip=cv2.erode(n,np.ones((1,k),'u1'),anchor=(0,0),borderType=cv2.BORDER_CONSTANT,borderValue=0.)
        _,height,_,(a,j)=cv2.minMaxLoc(strip)
        if height<3:break
        if k*height>best:
            h=int(height);best=k*h
            box=(a,j-h+1,k,h)
        if k==nx:break
        k=min(nx,k+max(1,k//9))
    if box is None:return
    a,b,w,h=box;i=a+w
    row=n[b+h-1]
    while a>0 and row[a-1]>=h:a-=1
    while i<nx and row[i]>=h:i+=1
    return a,b,i-a,h

def steps(z):
    # Work along the long dimension. A persistent change should be
    # visible in the interior and at both shoulders. Never cut a narrow
    # group of chimneys or a single step in the terrain.
    n=z.shape[1]
    if n<19 or z.shape[0]<5 or (z==0).mean()>.055:return [(0,n)]
    v=np.median(z[1:-1],axis=0)
    if np.ptp(v)<14:return [(0,n)]
    a=np.pad(v,(2,2),mode='edge');v=np.median(np.lib.stride_tricks.sliding_window_view(a,5),axis=-1)
    diff=np.abs(np.diff(v))
    def divide(i,j):
        if j-i<16:return [(i,j)]
        d=diff[i+6:j-7]
        for t in np.argsort(d)[::-1]:
            if d[t]<7:return [(i,j)]
            k=i+7+t
            low=v[k-7:k-1];high=v[k+1:k+7]
            if abs(np.median(low)-np.median(high))<15:continue
            x=np.median(z[1:-1,k-6:k-1],axis=1)
            y=np.median(z[1:-1,k+1:k+6],axis=1)
            if max(np.mean(x-y>11),np.mean(y-x>11))<.57:continue
            return divide(i,k)+divide(k,j)
        return [(i,j)]
    return divide(0,n)

def wings(g,x,y,l,w,r,tags,use,flag,fam,surface,count):
    nx,ny=ceil(l),ceil(w)
    c,s=cos(r),sin(r)
    du=l/nx;dv=w/ny
    mask=np.zeros((ny,nx),'u1')
    parts=[]
    for ring in sh.get_rings(g):
        a,b=(sh.get_coordinates(ring)-[x,y]).T
        parts.append(np.rint(np.column_stack((((a*c+b*s)+l/2)/du-.5,((b*c-a*s)+w/2)/dv-.5))*32).astype('i4'))
    if not parts:return []
    cv2.fillPoly(mask,parts,1,shift=5)
    z=None
    if surface.metre(x,y):
        u=(np.arange(nx)+.5)[None,:]*du-l/2
        v=(np.arange(ny)+.5)[:,None]*dv-w/2
        z,fine=surface.above(x+u*c-v*s,y+u*s+v*c)
        if not fine:z=None
        else:
            roof=((z>=13)|(z==0)).astype('u1')
            area=cv2.countNonZero(mask)
            if cv2.countNonZero(roof&mask)>.31*area:
                roof=cv2.morphologyEx(roof,cv2.MORPH_CLOSE,np.ones((3,3),'u1'))
                roof=cv2.dilate(roof,np.ones((3,3),'u1'))
                if cv2.countNonZero(roof&mask)<area-.035*area:
                    count['open_yards']+=1
                    mask&=roof
    raw=cv2.countNonZero(mask)
    if raw<60:return []
    if raw>.946*nx*ny and z is None:return []
    # Smooth isolated missing samples and very small plan crenellations.
    mask=cv2.morphologyEx(mask,cv2.MORPH_CLOSE,np.ones((3,3),'u1'))
    bays=[]
    covered=0
    for k in range(min(17,3+raw//135)):
        a0,b0,n,m=cv2.boundingRect(mask)
        if n<3 or m<3:break
        rect=largest(mask[b0:b0+m,a0:a0+n])
        if rect is None:break
        a,b,d,h=rect;a+=a0;b+=b0
        if h*d<max(21,.012*raw) or min(h,d)==3 and h*d<42:break
        along=d*du>=h*dv
        span=d if along else h
        heights=z[b:b+h,a:a+d] if z is not None else None
        splits=steps(heights if along else heights.T) if heights is not None else [(0,span)]
        if len(splits)>1:count['stepped_halls']+=len(splits)-1
        for p,q in splits:
            u=(a+(.5*(p+q) if along else .5*d))*du-.5*l
            v=(b+(.5*h if along else .5*(p+q)))*dv-.5*w
            length=(q-p)*(du if along else dv)
            width=h*dv if along else d*du
            bays.append(Bay(x+u*c-v*s,y+u*s+v*c,normal(r if along else r+pi/2),
                            length-.045,width-.075,use,flag,fam,tags))
        covered+=d*h
        mask[b:b+h,a:a+d]=0
        if covered>raw*.968:break
    if not bays or covered<.59*raw:return []
    if len(bays)==1 and covered>.95*nx*ny:return []
    count['compound_wings']+=len(bays)
    return bays
