"""Wear and headlands from the same classified lines as low-level flying.

Keep the centimetre endpoints in each 600 m square, including clipped
neighbouring squares in all gutters. No names, tracks or legal access
information are projected. The same passage can be present twice in the
route source. The cell compositor always takes the strongest contribution.
"""
from .format import PACK,STAGE
from ..terrain import name,panes
import numpy as np,struct,ctypes as ct

_RECORD=np.dtype([('xy','<u2',4),('kind','u1'),('style','u1'),('size','u1'),
                  ('seed','u1'),('turn','i1',2)])
def read(root,x,y,u,v):
    file=root/'Environs'/(name(u,v)+'.site')
    if not file.is_file():return
    with file.open('rb') as f:
        meta=f.read(6416)
        if len(meta)!=6416 or struct.unpack_from('<8sii',meta)!=(b'OSNEAR01',u,v):
            raise ValueError(file)
        table=np.frombuffer(meta,'<u4',offset=16).reshape(400,4)
        lengths=table[:,1:].sum(1)
        offset=6416+np.cumsum(lengths)-lengths+table[:,1]
        if int(6416+lengths.sum())!=file.stat().st_size:raise ValueError(file)
        # Offsets relative to block SW reduce float roundoff at high northings.
        ix=np.flatnonzero(table[:,2])
        for i in ix:
            e=u+int(i%20)*600-x;s=v+int(i//20)*600-y
            if e < -600 or s < -600 or e>12000 or s>12000:continue
            f.seek(int(offset[i]));q=np.frombuffer(f.read(int(table[i,2])),_RECORD)
            q=q[q['kind']>=11]
            if not len(q):continue
            a=np.empty((len(q),8),'f4')
            a[:,:4]=q['xy']*.01+[e,s,e,s]
            for k,col in enumerate(('kind','style','size','seed')):a[:,4+k]=q[col]
            yield a
class Walks:
    def __init__(self,x,y,trial=False):
        pages=[v for u,b in sorted(panes(x,y))
               for v in read(STAGE if trial else PACK,x,y,u,b)]
        self.x=x;self.y=y
        self.data=np.concatenate(pages) if pages else np.empty((0,8),'f4')
        q=self.data
        self.e=np.maximum(q[:,0],q[:,2]);self.w=np.minimum(q[:,0],q[:,2])
        self.b=np.minimum(q[:,1],q[:,3]);self.t=np.maximum(q[:,1],q[:,3])
    def lines(self,p):
        x,y=p.w-self.x,p.s-self.y
        mask=(self.e>=x-6)&(self.t>=y-6)&(self.w<=x+3150)&(self.b<=y+3150)
        q=self.data[mask]
        q[:,:4]-=[x,y,x,y]
        return q
    def paint(self,p):
        return imprint(p.n,p.step,self.lines(p))

def imprint(n,m,q):
    from .render import lib
    q=np.ascontiguousarray(q,'f4')
    if q.ndim!=2 or q.shape[1]!=8:raise ValueError(q.shape)
    a=np.zeros((n,n),'u2')
    if not len(q):return a
    lib().walks(n,m,q.ctypes.data,len(q),a.ctypes.data)
    return a
