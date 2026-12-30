"""Page the mapped roadside paths at a pitch of two centimetres.
Each overlapping page clips the same strip against its own ground triangles.
"""
import hashlib,struct,json,argparse
from pathlib import Path
import numpy as np
from .pavements import source,out,version,stamp,write
ORIGIN=np.array([64000,-4200],np.int64)*50
cols,rows=1080,1700
fmt=np.dtype([('a','<i2',2),('b','<i2',2),('half','u1'),('kind','u1'),
              ('start','i1'),('end','i1'),('seed','<u2'),('run','<u2')])
assert fmt.itemsize==16

def split(data,points,seen):
    ids=data[:,0]
    assert len(np.unique(ids))==len(ids)
    previous=len(seen)
    take=np.fromiter((int(v) not in seen for v in ids),dtype=bool,count=len(data))
    seen.update(ids.tolist())
    assert len(seen)-previous==take.sum()
    data=data[take]
    if not len(data):return
    ids,offset,count,k,f,width,flags=data.T
    pos=np.repeat(np.arange(len(ids)),count-1)
    i=offset[pos]+np.arange(len(pos))-(np.cumsum(count-1)-(count-1))[pos]
    a=(points[i].astype('i8')+1)//2
    b=(points[i+1].astype('i8')+1)//2
    ok=np.square(b-a).sum(1)>9
    a,b,pos=a[ok],b[ok],pos[ok]
    length=np.linalg.norm(b-a,axis=1)/50
    assert (length<4500).all()
    # Keep one pair of normals per mapped corner even if a long leg
    # must be broken down for local obstacle and height tests.
    chunks=np.ceil(length/7.95).astype('i8')
    which=np.repeat(np.arange(len(a)),chunks)
    ordinal=np.arange(len(which))-(np.cumsum(chunks)-chunks)[which]
    def point(n):
        return a[which]+np.rint((b[which]-a[which])*(n/chunks[which])[:,None]).astype('i8')
    a,b,pos=point(ordinal),point(ordinal+1),pos[which]
    run=np.linalg.norm(b-a,axis=1)/50
    assert np.all(run>.055)
    direction=(b-a)/(run*50)[:,None]
    u,v=direction[:-1],direction[1:]
    j=pos
    default=np.where(k[j]==2,1.88,np.where((flags[j]&2)!=0,2.45,1.60))
    half=np.clip(np.where(width[j]>0,width[j]*.005,default*.5),.48,1.90)
    turn=(u[:,0]*v[:,1]-u[:,1]*v[:,0])/np.maximum(1.+(u*v).sum(1),.12)
    joined=(j[1:]==j[:-1])&(a[1:]==b[:-1]).all(1)
    cutoff=np.minimum(1.2,.42*np.minimum(run[1:],run[:-1])/half[1:])
    m=np.rint(100*np.clip(turn,-cutoff,cutoff)*joined).astype('i1')
    rec=np.zeros(len(a),fmt)
    rec['half']=np.rint(half*100).astype('u1')
    rec['kind']=(k[j]|(f[j]<<2)|(flags[j]<<4)).astype('u1')
    rec['start'][1:]=m
    rec['end'][:-1]=-m
    rec['seed']=((ids[j]*2654435761)>>15).astype('u2')
    along=np.cumsum(run)-run
    initial=np.maximum.accumulate(np.where(np.r_[True,j[:-1]!=j[1:]],np.arange(len(j)),0))
    rec['run']=np.rint((along-along[initial])*100).astype('u2')
    return a,b,run,rec

def pages(a,b,rec):
    # The largest allowed half width and skew reach less than 3 m.
    sw=(np.minimum(a,b)-ORIGIN-155)//30000
    ne=(np.maximum(a,b)-ORIGIN+155)//30000
    assert (ne-sw<=1).all()
    for i,j in [(0,0),(1,0),(0,1),(1,1)]:
        z=(ne[:,0]-sw[:,0]>=i)&(ne[:,1]-sw[:,1]>=j)
        base=sw+[i,j]
        z&=(base[:,0]>=0)&(base[:,0]<cols)&(base[:,1]>=0)&(base[:,1]<rows)
        origin=ORIGIN+30000*base[z]
        sub=rec[z].copy()
        sub['a']=a[z]-origin;sub['b']=b[z]-origin
        yield (base[z,1]*cols+base[z,0]).astype('i4'),sub

def pack(file):
    files=sorted(out.glob('*.npz'))
    assert len(files)==49
    ids=[];encoded=[];seen=set();total=np.zeros(4,dtype='f8');routes=np.zeros(4,dtype='i8')
    for path in files:
        with np.load(path)as z:
            assert int(z['version'])==version
            data=split(z['ways'],z['xy'],seen)
        if data is None:continue
        a,b,run,rec=data
        total+=np.bincount(rec['kind']&3,run,minlength=4)
        routes+=np.bincount(rec['kind']&3,minlength=4)
        for ix,r in pages(a,b,rec):
            ids.append(ix);encoded.append(r)
    k=np.concatenate(ids)
    records=np.concatenate(encoded)[np.argsort(k,kind='stable')]
    counts=np.bincount(k,minlength=cols*rows)
    offsets=np.r_[0,np.cumsum(counts)].astype('<u4')
    assert len(records)==offsets[-1] and counts.max()<=8192
    for field in ('a','b'):
        assert records[field].min()>=-610 and records[field].max()<=30610
    buffer=struct.pack('<8sII',b'OSPAVE01',len(records),len(offsets))+offsets.tobytes()+records.tobytes()
    result=dict(ways=len(seen),length_km=np.round(total[1:]/1e3,3).tolist(),segments=routes[1:].tolist(),
                records=len(records),pages=int((counts>0).sum()),maximum=int(counts.max()),
                bytes=len(buffer),sha256=hashlib.sha256(buffer).hexdigest())
    write(file,buffer)
    assert file.read_bytes()==buffer
    write(out/'verified.json',json.dumps(result).encode())
    stamp('Mapped pavements, crossings and islands',result)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('dest',type=Path)
    pack(p.parse_args().dest)

