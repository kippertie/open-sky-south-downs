"""Sparse 16-byte finish records for a particular ordering of roof plans.

A keyed table keeps scene-wide dwelling data at 20 bytes per plan. The
record number is *local* to its 600 m page. The central Downs is a single
virtual page in the exact replacement order of Houses/Downs.bin.
"""
import struct,zlib
from pathlib import Path
import numpy as np

header=struct.Struct('<8siiII400H')
record=struct.Struct('<H8Bbb4B')
layout=np.dtype([('index','<u2'),('flags','u1'),('quality','u1'),('wall','3u1'),('roof','3u1'),
                 ('a','i1'),('b','i1'),('length','u1'),('span','u1'),('bearing','u1'),('street','u1')])
assert record.size==layout.itemsize==16 and header.size==824
magic=b'OSDYE004'
LODGE=128
UNITS=64
SHOP=32
WALL,ROOF,SOLAR,OUTLINE,PRESENCE=1,2,4,8,16

def offsets(sizes):
    return np.cumsum(np.r_[np.int64(0),sizes[:-1]],dtype='i8')

def read(path,sizes,x,y,raw=None):
    data=path.read_bytes()
    tag,u,v,total,crc,*groups=header.unpack_from(data)
    assert tag in (magic,b'OSDYE003',b'OSDYE002',b'OSDYE001') and (u,v)==(x,y) and total==sum(sizes) and len(sizes)==400,path
    if raw is not None:assert zlib.crc32(raw)==crc,path
    q=np.frombuffer(data,layout,offset=header.size)
    assert len(q)==sum(groups) and max(groups,default=0)<=50000,path
    if not len(q):return np.empty(0,'i8'),q
    page=np.repeat(np.arange(400),groups)
    assert np.all(q['index']<np.asarray(sizes)[page]),path
    idx=offsets(sizes)[page]+q['index']
    assert (np.diff(idx)>0).all(),path
    f=q['flags']
    lodges=f==LODGE
    assert (f>0).all()and ((f<=64)|lodges).all(),path
    work=f==UNITS
    if tag!=magic:assert not lodges.any(),path
    if tag not in (magic,b'OSDYE003'):assert not work.any(),path
    assert np.all(np.isin(q['bearing'][lodges],[1,2,3,4])),path
    for field in ('wall','roof','quality','a','b','span','street'):
        assert not np.any(q[field][lodges]),path
    assert np.all(q['length'][lodges]<64),path
    masks=q['length'][work].astype('u2')+(q['span'][work].astype('u2')<<8)
    assert np.all((masks&(masks-1))!=0),path
    shop=(f&SHOP)>0
    if tag==b'OSDYE001':assert not shop.any()
    assert np.array_equal(shop,(q['street']&31)>0),path
    assert (q['street']&31).max()<=18 and (q['street']>>5).max()<=4,path
    assert np.array_equal((q['street']>>5)>0,(q['quality']>>4)>0),path
    assert not np.any(((q['street']>>5)>0)&~shop),path
    assert np.all(((f&24)==0)|((f&28)==12)|((f&28)==20)),path
    assert np.all(work|(((f&OUTLINE)>0)==((q['length']>0)&(q['span']>0)))),path
    assert np.all(q['bearing']<180)and min(q['a'].min(),q['b'].min())>=-127,path
    return idx,q

def painter(path,sizes,x,y,raw=None):
    """Three exact 24-bit integers per observed roof carried by float32."""
    data=np.zeros((sum(sizes),3),dtype='u4')
    if not path.exists():return data
    k,q=read(path,sizes,x,y,raw)
    m=q['flags']&ROOF!=0
    data[k[m],0]=1+q['roof'][m].astype('u4')@np.array([65536,256,1],'u4')
    u=q['a'].astype('i4')+128;v=q['b'].astype('i4')+128
    data[k,1]=q['flags'].astype('u4')+(u<<8)+(v<<16)
    data[k,2]=q['length'].astype('u4')+q['span'].astype('u4')*256+q['bearing'].astype('u4')*65536
    return data

