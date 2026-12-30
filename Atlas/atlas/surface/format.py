"""A ground image and a separate, lossless occupancy and height channel."""
from pathlib import Path
import os,struct,zlib,cv2,numpy as np
from ..terrain import SRC,name,write,full
STAGE=SRC.parent/'stage'
PACK=SRC.parent/'pack'
HEADER=struct.Struct('<8sii20I')
RECORD=struct.Struct('<iiI')
INDEX=struct.Struct('<8sII')
CHUNK=struct.Struct('<II')
def encode(rgb,kind,quality):
    n=len(kind)
    assert n in (2048,3072) and rgb.shape==(n,n,3) and kind.shape==(n,n)
    ok,jpeg=cv2.imencode('.jpg',np.ascontiguousarray(rgb[::-1,:,::-1]),[cv2.IMWRITE_JPEG_QUALITY,quality])
    if not ok:raise ValueError('JPEG write failed')
    aux=zlib.compress(kind[::-1].tobytes(),3)
    data=jpeg.tobytes()+aux
    return CHUNK.pack(jpeg.nbytes,zlib.crc32(data))+data
def decode(payload,size):
    offset,c=CHUNK.unpack_from(payload)
    assert 0<offset<len(payload)-CHUNK.size and c==zlib.crc32(payload[CHUNK.size:])
    pix=cv2.imdecode(np.frombuffer(payload,'u1',offset,CHUNK.size),cv2.IMREAD_COLOR)
    assert pix.shape==(size,size,3)
    aux=np.frombuffer(zlib.decompress(payload[CHUNK.size+offset:]),'u1').reshape(size,size)
    return pix[::-1,:,::-1],aux[::-1]
def entry(path,verify=False):
    with path.open('rb') as f:
        sig,x,y,*lengths=HEADER.unpack(f.read(HEADER.size))
        assert sig==b'OSVSTA01' and path.stem==name(x,y)
        assert sum(lengths)+HEADER.size==path.stat().st_size
        assert all(0<=b<=28*1024**2 for b in lengths)
        mask=sum(1<<i for i,j in enumerate(lengths)if j)
        if verify:
            for i,k in enumerate(lengths):
                if k:decode(memoryview(f.read(k)),2048 if i<4 else 3072)
            assert f.tell()==path.stat().st_size
    return (x,y,mask)
def save(dst,x,y,pages):
    assert len(pages)==20
    head=HEADER.pack(b'OSVSTA01',x,y,*map(len,pages))
    write(dst/(name(x,y)+'.pan'),head+b''.join(pages))
def index(dst,complete=False,verify=False):
    rows=sorted(entry(p,verify)for p in dst.glob('*.pan'))
    coords={(x,y)for x,y,m in rows}
    assert coords<=full and len(coords)==len(rows)
    if complete:assert coords==full,len(full-coords)
    near=sum((m>>4).bit_count()for x,y,m in rows)
    mid=sum((m&15).bit_count()for x,y,m in rows)
    data=INDEX.pack(b'OSVSTR01',len(rows),near+mid)+b''.join(RECORD.pack(*r)for r in rows)
    write(dst/'Index.bin',data)
    return dict(blocks=len(coords),mid=mid,near=near,bytes=sum(p.stat().st_size for p in dst.glob('*.pan')))
