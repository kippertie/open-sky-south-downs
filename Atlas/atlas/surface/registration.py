"""Register the soaring view to the installed 2 m crop map.

Read one plane out of each existing 600 m field page. A cell holds the
original renderer tag, with bit 8 set for the early two-plane surveys.
Use the neighbouring owner's interior at panel edges. We only read a
single 72 m crop of those pages and never sample a duplicated gutter.
"""
from functools import lru_cache
import os,mmap,struct,zlib
import numpy as np
from ..terrain import SRC,OLD,panes,areas,original,name
from .format import PACK

def sources(x,y):
    for a,b in panes(x,y):
        if (a,b) in areas or (a,b) in original:
            # Finished contains overlays only. An unchanged or
            # mostly offshore block comes directly from the base pack,
            # exactly as in atlas.provision.inventory().
            file=name(a,b)+'.pages'
            revised=PACK/'Finished'/file
            if revised.is_file():yield revised
            elif (a,b) in original:yield OLD/'XC'/file
            else:yield PACK/'Atlas'/file
    if x<=568000 and x+12000>=460000 and y<=152400 and y+12000>=91800:
        yield OLD/'LashamTiles.bin'
        yield OLD/'Swards.bin'

@lru_cache(2)
def legacy(file):
    index={}
    with file.open('rb')as fd:
        if file.name=='Swards.bin':
            assert fd.read(8)==b'SDTURF01'
            sizes=np.fromfile(fd,'<u4',180*67)
            pos=fd.tell()
            for k,n in enumerate(sizes):
                if n:index[460000+600*(k%180),91800+600*(k//180)]=(pos,int(n),True)
                pos+=int(n)
        else:
            assert struct.unpack('<8sII',fd.read(16))==(b'SDARM002',48,34)
            pos=16
            for j in range(34):
                for i in range(48):
                    fd.seek(pos)
                    length,raw,wet,crop=struct.unpack('<4I',fd.read(16))
                    pos+=16+length
                    if crop:index[460000+600*i,132000+600*j]=(pos,crop,not (1<=i<25 and 7<=j<31))
                    pos+=crop
        assert pos==file.stat().st_size
    return index

def pages(file,buf):
    if file.name.endswith('.pages'):
        sig,x,y=struct.unpack_from('<8sii',buf)
        assert sig==b'OSXC0002' and file.stem==name(x,y)
        sizes=np.frombuffer(buf,dtype='<u4',count=1600,offset=16).reshape(400,4).copy()
        ends=np.cumsum(sizes[:,0].astype('i8')+sizes[:,3])
        assert ends[-1]<=len(buf)-6416
        ends+=len(buf)-ends[-1]
        for k in np.flatnonzero(sizes[:,3]):
            n=int(sizes[k,3])
            yield x+600*int(k%20),y+600*int(k//20),int(ends[k])-n,n,False
    else:
        for (x,y),(pos,n,early)in legacy(file).items():
            yield x,y,pos,n,early

class Register:
    def __init__(self,x,y):
        self.x=x-72;self.y=y-72
        self.grid=np.zeros((6072,6072),'u2')
        occupied=set()
        for file in sources(x,y):
            with file.open('rb')as fd,mmap.mmap(fd.fileno(),0,access=mmap.ACCESS_READ)as buf:
                for e,n,pos,length,early in pages(file,buf):
                    a=(e-self.x)//2;b=(n-self.y)//2
                    i=max(a,0);j=max(b,0);u=min(a+300,6072);v=min(b+300,6072)
                    if i>=u or j>=v:continue
                    assert (e,n)not in occupied,(file,e,n)
                    occupied.add((e,n))
                    first=zlib.decompressobj().decompress(buf[pos:pos+length],308*308)
                    q=np.frombuffer(first,'u1').reshape(308,308)[4+j-b:4+v-b,4+i-a:4+u-a]
                    self.grid[j:v,i:u]=q
                    if early:self.grid[j:v,i:u]|=256
    def piece(self,p):
        # 1 m and 3 m sample centres fall inside a source texel. The 2 m
        # grid shares the sample centres of the original field planes.
        z=np.arange(p.n)*p.step+p.step//2
        return self.grid[np.ix_((z+p.s-self.y)//2,(z+p.w-self.x)//2)]
