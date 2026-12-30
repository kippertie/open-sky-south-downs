"""Assess lossless native relief storage on geographically spread pages.

Only compare reversible transforms on already quantised samples. The
reference bytes are from the same unmodified .fine shipping candidates.
"""
from pathlib import Path
from ..native import HEADER,PAYLOAD,SRC,OUT
import numpy as np,zlib,ctypes as ct,time,sys,struct
from collections import Counter
def sample(count=170,offset=1):
    files=sorted(p for p in (OUT.parent/'Ridges').glob('*.fine') if p.stat().st_size>HEADER)
    order=np.random.default_rng(74005+offset)
    for i in order.choice(len(files),count,replace=count>len(files)):
        p=files[i]
        with p.open('rb')as f:
            a=np.frombuffer(f.read(HEADER),'<u4',offset=16)
            k=int(order.choice(np.flatnonzero(a)))
            f.seek(HEADER+int(a[:k].sum()))
            c=f.read(int(a[k]))
            yield p,k,c
def run(n):
    records=SRC/'study'/'fine.sample'
    with records.open('wb')as f:
        for p,k,c in sample(n):
            f.write(struct.pack('<I',len(c)))
            f.write(c)
    print(records,n,flush=True)
def chunks():
    with (SRC/'study'/'fine.sample').open('rb')as f:
        while data:=f.read(4):
            yield f.read(struct.unpack('<I',data)[0])
def entropy(x):
    a=np.bincount(x.ravel().astype('u2'))
    y=a[a>0]/x.size
    return -np.sum(y*np.log2(y))*x.size/8
def zz(d):
    return ((d<<1)^(d>>15)).view('u2')
def test(n):
    cnt=Counter();dist=Counter();tick=time.monotonic()
    for i,c in enumerate(chunks()):
        if i>=n:break
        a=zlib.decompress(c)
        assert len(a)==PAYLOAD
        cnt['packed']+=len(c)
        h=np.frombuffer(a,'<i2',count=601*601).reshape(601,601)
        v=np.frombuffer(a,'u1',offset=601*601*2).reshape(600,600)
        cnt['h']+=len(zlib.compress(h.tobytes(),4));cnt['veg']+=len(zlib.compress(v.tobytes(),4))
        # Predict both from the previous vertex and from the previous row.
        d=h.copy();d[1:]-=h[:-1]
        e=h.copy();north=h[1:,:]
        e[1:,1:]-=((h[:-1,1:].astype('i4')+h[1:,:-1]+1)>>1).astype('i2')
        for name,x in [('first',h),('cross',d),('mean',e)]:
            z=zz(x);tail=z[z>=255]
            cnt[name+' bits']+=entropy(z)
            cnt[name+' shuffle']+=len(zlib.compress(z.astype('u1').tobytes()+(z>>8).astype('u1').tobytes(),4))
            y=np.minimum(z,255).astype('u1')
            cnt[name+' narrow']+=len(zlib.compress(y.tobytes()+tail.tobytes(),4))
            cnt[name+' spill']+=len(tail)*2
            if name=='cross':
                for cut in [1,3,7,15,31,64,127,255]:
                    dist[cut]+=np.count_nonzero(z<cut)
        cnt['veg raw entropy']+=entropy(v)
        for k in [4,8,16]:
            plane=v.reshape(600//k,k,600//k,k).transpose(0,2,1,3) if not 600%k else None
            if plane is None:continue
            cnt['veg blocks '+str(k)]+=len(zlib.compress(plane.tobytes(),4))
    print('seconds',round(time.monotonic()-tick,3))
    print('distribution',[(k,round(z/(601*601*n),3))for k,z in dist.items()])
    for k,z in cnt.items():print(k,round(z/n/1000,3),'GB pro rata',round(65*z/cnt['packed'],3))
if __name__=='__main__':
    run(int(sys.argv[1]))
    test(int(sys.argv[2]))
