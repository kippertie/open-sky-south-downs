"""Match the modelled skylines and rooftop breaks to the aerial layer."""
import struct,os,hashlib
import numpy as np
from functools import lru_cache

def fingerprint(root):
    f=root/'Monuments/Index.bin'
    if not f.is_file():
        if root.name=='stage':return 'preview-without-landmarks'
        raise FileNotFoundError(f)
    with f.open('rb')as stream:
        return hashlib.file_digest(stream,'sha256').hexdigest()
@lru_cache(2)
def book(path,stamp):
    raw=np.memmap(path,dtype='u1',mode='r')
    tag,n,m,vertices,width=struct.unpack_from('<8s4I',raw)
    assert tag==b'OSPLCE01' and width==14 and vertices%3==0
    assert len(raw)==24+28*n+36*m+14*vertices
    rows=np.frombuffer(raw,'<u4',count=n*7,offset=24).reshape(-1,7)
    assert np.all(rows[1:,0]>rows[:-1,0])and np.all(rows[:,0]<1080*1700)
    assert np.all(rows[:,2:5]%3==0)
    assert np.all(rows[:,1:5].astype('i8').sum(axis=1)<=vertices)
    assert np.all(rows[:,5:].astype('i8').sum(axis=1)<=m)
    return raw,rows[:,0].copy()
class Skyline:
    def __init__(self,root,x,y):
        self.x=x;self.y=y
        self.hidden=self.visible=0
        self.raw=None
        path=root/'Monuments/Index.bin'
        if not path.exists()and root.name=='stage':return
        self.raw,self.ids=book(path,path.stat().st_mtime_ns)
    def keep(self,data):
        if not len(data)or self.raw is None:return np.ones(len(data),bool)
        from .render import lib
        points=np.ascontiguousarray(data[:,:2],'f8')
        out=np.empty(len(data),'u1')
        lib().skyline_hide(self.raw.ctypes.data,self.x,self.y,len(points),points.ctypes.data,out.ctypes.data)
        self.hidden=int((out==0).sum())
        return out!=0
    def active(self,p):
        # A vertex may lie up to 819.2 m either side of the owning cell
        # centre. Include long bridge decks from the neighbouring cells.
        x0=max(0,(p.w-64300-820)//600)
        x1=min(1079,(p.w+3144-64300+820)//600)
        y0=max(0,(p.s+3900-820)//600)
        y1=min(1699,(p.s+3144+3900+820)//600)
        starts=1080*np.arange(y0,y1+1,dtype='u4')
        lo=np.searchsorted(self.ids,starts+x0)
        hi=np.searchsorted(self.ids,starts+x1+1)
        return np.concatenate([np.arange(a,b,dtype='u4')for a,b in zip(lo,hi)if b>a])if np.any(hi>lo)else ()
    def project(self,p,rgb,kind):
        if self.raw is None:return
        from .render import lib
        rows=self.active(p)
        if not len(rows):return
        depth=p.blank('u2')
        ground=np.ascontiguousarray(p.earth,'f4')
        assert ground.shape==kind.shape==depth.shape
        self.visible+=lib().skyline_top(self.raw.ctypes.data,p.n,p.step,p.w,p.s,rows.ctypes.data,
            len(rows),ground.ctypes.data,rgb.ctypes.data,kind.ctypes.data,depth.ctypes.data)
