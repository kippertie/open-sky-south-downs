"""Rasterise the land and structure evidence and synthesise orthogonal
late-season reflectance. Each page contains a coverage and height channel
used for dynamic light and to protect streets during seasonal grading.
"""
import ctypes as ct,numpy as np,cv2,time,zlib,os
from functools import lru_cache
from .sources import Observation
from .plots import Sheet
from .registration import Register
from ..terrain import SRC,name,stamp
from .format import save,encode,PACK,STAGE,index
from pathlib import Path
class Pointers(ct.Structure):
    _fields_=[(k,ct.c_int) for k in 'n step east north dx dy'.split()]+[(k,ct.c_void_p)for k in
              'rgb height median survey steep use aero road fields crop roof plan gardens margin walks registered'.split()]
@lru_cache(None)
def lib():
    path=Path(os.environ.get('ATLAS_LIBFIELD',SRC.parent/'tmp/libfield.dylib'))
    f=ct.CDLL(str(path))
    f.paint.argtypes=(ct.POINTER(Pointers),ct.c_void_p,ct.c_void_p)
    f.paint.restype=None
    f.dress.argtypes=(ct.c_void_p,ct.c_int,ct.c_int,ct.c_int)
    f.dress.restype=None
    ptr=ct.c_void_p;num=ct.c_int
    f.walks.argtypes=[num,num,ptr,num,ptr]
    f.walks.restype=None
    f.skyline_hide.argtypes=[ptr,num,num,num,ptr,ptr]
    f.skyline_hide.restype=None
    f.skyline_top.argtypes=[ptr,num,num,num,num,ptr,num,ptr,ptr,ptr,ptr]
    f.skyline_top.restype=ct.c_uint
    return f
def bank_distance(survey,heights,roads,step):
    """Metres to a measured bank, wood edge, plotted route or parcel seam.
    The full open strip on both sides of a speculative crop edge remains
    available to the distance transform. Do not rasterise the class as a
    real boundary or create a headland parallel to a satellite pixel.
    """
    live=(cv2.dilate(survey,None)==cv2.erode(survey,None)).astype('u1')
    raised=(heights>=8).astype('u1')
    if step==1:raised=cv2.morphologyEx(raised,cv2.MORPH_OPEN,np.ones((3,3),'u1'))
    # A path crossing a field is not a boundary of cultivation. Only
    # form banks on the surveyed higher returns and substantial dividers.
    live[(raised!=0)|((roads>=3)&(roads<=13))]=0
    return np.minimum(cv2.distanceTransform(live,cv2.DIST_L2,5)*step,42)

def panel(p,sensors,profile=None):
    t=time.perf_counter();step=p.step;n=p.n
    rays=sensors.piece(p)
    t1=time.perf_counter()
    if rays is None:return None
    grids=p.layers();fields=grids[3]
    survey=p.boundaries(fields,grids[4])
    distance=np.rint(5*bank_distance(survey,rays[1],grids[2],step)).astype('u1')
    del survey
    inputs=tuple(np.ascontiguousarray(a)for a in (*rays,*grids,distance,p.parent.walks.paint(p),p.parent.register.piece(p)))
    assert all(a.dtype==np.dtype(d) for a,d in zip(inputs,('u1',)*8+('u2','f4','u2','f4','u2','u1','u2','u2')))
    assert all(a.shape[:2]==(n,n)for i,a in enumerate(inputs)if i not in (9,11))
    block=Pointers(n,step,p.w,p.s,p.w-p.parent.x,p.s-p.parent.y,*[a.ctypes.data for a in inputs])
    rgb=np.empty((n,n,3),'u1');kind=np.empty((n,n),'u1')
    t2=time.perf_counter()
    lib().paint(ct.byref(block),rgb.ctypes.data,kind.ctypes.data)
    p.parent.skyline.project(p,rgb,kind)
    if profile is not None:
        profile.append([t1-t,t2-t1,time.perf_counter()-t2])
    return rgb,kind
def reduce3(rgb,kind):
    if len(kind)==1048:return rgb,kind
    size=(1048,1048)
    pix=cv2.resize(rgb,size,interpolation=cv2.INTER_AREA)
    # Heights are continuous. The rest are discrete ground classes.
    # Preserve the dominant ground while retaining the partial opacity
    # where several small crowns occupy one low-resolution pixel.
    avg=cv2.resize(np.maximum(16,kind),size,interpolation=cv2.INTER_AREA)
    centre=cv2.resize(kind,size,interpolation=cv2.INTER_NEAREST_EXACT)
    tag=np.where(avg>18,avg,np.minimum(centre,15)).astype('u1')
    tag[(avg<=18)&(centre>15)]=1
    return pix,tag
def render(x,y,dst,steps,trial=False,inspect=None,only=None,quality=92,verbose=False):
    tick=time.monotonic()
    data=Sheet(x,y,trial);data.register=Register(x,y);info=[];out=[b'']*20;blank=0
    assert data.plans.flags.c_contiguous and data.plans.shape[1]==23
    lib().dress(data.plans.ctypes.data,len(data.plans),x,y)
    assert np.isfinite(data.plans).all()
    with Observation(x,y,trial) as sensor:
        for q in range(4):
            rgb=np.zeros((2048,2048,3),'u1');kind=np.zeros((2048,2048),'u1')
            some=False
            for row in range(2):
                for col in range(2):
                    a,b=2*(q&1)+col,2*(q>>1)+row
                    k=a+4*b
                    if only is not None and k not in only:continue
                    step=int(steps[k]);w=x+a*3000;s=y+b*3000
                    p=data.cell(w-72,s-72,step)
                    z=panel(p,sensor,info)
                    if verbose:stamp('colour',w,s,step,'sea' if z is None else np.round(info[-1],2).tolist())
                    if z is None:
                        blank+=1;low=np.full((1048,1048,3),[59,85,91],'u1');h=np.full((1048,1048),3,'u1')
                    else:
                        im,aux=z;some=True
                        if inspect:
                            inspect.mkdir(exist_ok=True,parents=True)
                            cv2.imwrite(str(inspect/(name(w,s)+'.jpg')),im[::-1,:,::-1],[cv2.IMWRITE_JPEG_QUALITY,95])
                            cv2.imwrite(str(inspect/(name(w,s)+'.png')),aux[::-1])
                        if step==1:
                            out[k+4]=encode(im[36:-36,36:-36],aux[36:-36,36:-36],quality)
                        low,h=reduce3(im,aux)
                    # 72 m halo on the outside. Meet exactly on a 3 m
                    # centre grid through the middle of each 6 km pane.
                    U=slice(col*1024,(col+1)*1024);V=slice(row*1024,(row+1)*1024)
                    u=slice(col*24,col*24+1024);v=slice(row*24,row*24+1024)
                    rgb[V,U]=low[v,u];kind[V,U]=h[v,u]
                    del z,low,h
            if some:out[q]=encode(rgb,kind,93)
    if only is None:save(dst,x,y,out)
    counts=np.array(list(map(len,out)))
    return dict(x=x,y=y,bytes=int(counts.sum()),near=int(counts[4:].sum()),mid=int(counts[:4].sum()),
            hidden=data.skyline.hidden,profile_pixels=data.skyline.visible,
            panels=int((counts[4:]>0).sum()),sea=blank,seconds=round(time.monotonic()-tick,2),
            phases=[round(float(v),2)for v in np.sum(info,0)] if info else [])
if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('blocks',nargs='+');p.add_argument('--only',nargs='+',type=int)
    p.add_argument('--inspect',action='store_true');p.add_argument('--step',type=int,default=1)
    a=p.parse_args();dst=STAGE/'Surface';dst.mkdir(parents=True,exist_ok=True)
    for k in a.blocks:
        x,y=map(int,k.split('_'))
        stamp(render(x,y,dst,[a.step]*16,True,SRC/'study'/'colour'if a.inspect else None,a.only,verbose=True))
    if not a.only:stamp(index(dst,False,True))
