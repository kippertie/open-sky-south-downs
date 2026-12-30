"""Seaward and landward foreshore limits at 6 m, independent of current tide.

Run after all 5 m terrain and higher-priority land-use coverage is available.
A 2064 by 2064 grid of samples plus extra scratch margin is evaluated together for
each 12 km block. Its four 6 km parts duplicate 72 m across adjacent edges.
All sampling takes place on cell centres. Signed distances are positive inland.
"""
import argparse,collections,hashlib,os,time,traceback,zlib,struct,json
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor,as_completed
from ..terrain import SRC,HOME,full,areas,original,panes,cover,name,path,stamp,write
from .. import landuse
from bake.maps import read
from rasterio.features import rasterize
from rasterio.transform import Affine
import cv2,shapely as sh,numpy as np
HEADER=struct.Struct('<8sii4I')
ROOT=SRC.parent
# OSM and OS tiles have 220 m of overlap. Compute the extra area against
# the neighbouring owners for the signed distances, then truncate them.
P=32
SIZE=2000+2*P
STEP=6
PAD=P*STEP
def mark(seq,x,y,step=STEP,n=SIZE,all_touched=False):
    if not len(seq):return np.zeros((n,n),'u1')
    return rasterize(seq,out_shape=(n,n),transform=Affine(step,0,x-PAD,0,step,y-PAD),
                     all_touched=all_touched,default_value=1,dtype='uint8')
def shore(distance):
    # +/-116 m linear. The subpixel contour is half way between the
    # nearest pair of opposite cell centres.
    binary=distance.astype('u1')
    a=cv2.distanceTransform(1-binary,cv2.DIST_L2,5)
    b=cv2.distanceTransform(binary,cv2.DIST_L2,5)
    s=(a-b)*STEP
    s-=np.sign(s)*3.
    return np.uint8(np.clip(np.rint(cv2.GaussianBlur(s.clip(-136,136),(5,5),.70))+128,1,255))
def relief(x,y):
    a=np.full((2480,2480),np.nan,'f4')
    for i,j in panes(x,y):
        f=path(i,j)
        if not f.is_file():continue
        block=np.memmap(f,'<i2',mode='r',shape=(2,2400,2400))
        u=(i-x)//5+40;v=(j-y)//5+40
        l=max(u,0);r=min(u+2400,2480);b=max(v,0);t=min(v+2400,2480)
        z=block[0,b-v:t-v,l-u:r-u]
        a[b:t,l:r]=np.where(z>-32768,z*.05,np.nan)
    i=(np.arange(SIZE,dtype='f4')*STEP+200-PAD+STEP*.5)/5-.5
    X,Y=np.meshgrid(i,i)
    return cv2.remap(a,X,Y,cv2.INTER_NEAREST)
def block(x,y,db,usage):
    def layer(k):return mark(db.get(k,([],))[0],x,y).view(bool)
    wet=layer(78)
    strand=layer(79)
    # OS maps stop at the end of some offshore 10 km sheets. Require
    # matching evidence in the continuous national sea mask and DTM.
    elev=relief(x,y);known=np.isfinite(elev);g=np.nan_to_num(elev)
    sea=cover(x-PAD,y-PAD,SIZE,SIZE,STEP)==0
    bare=layer(49)
    def use(*tags):return mark([p for k in tags for p in usage.get(k,())],x,y).view(bool)
    built=use('industrial','port','railway','paved','parking')
    marsh=use('mud','marsh','wetland')
    rock=use('bare_rock')|bare
    beach=use('beach','sand')
    shingle=use('shingle')
    wood=use('woodland','mixed_woodland','broadleaf','conifer')
    land=use('residential','commercial','garden')
    valid_back=(g<.25)&~(built|land|rock|wood)
    wet|=sea&valid_back
    high=wet|strand
    low=wet&~strand
    for layer_ in (high,low):
        layer_[(g>2.65)&known]=False
        layer_[rock&(g>1.35)]=False
    if not high.any()or low.all():return None
    a=shore(high);b=shore(low)
    b=np.maximum(a,b)
    # Exposed faces require a mapped cliff or actual relief. Paint never
    # turns a strip of light-coloured foreshore into a vertical cliff.
    end=cv2.dilate(g,None);start=cv2.erode(g,None)
    supported=cv2.dilate(known.astype('u1'),None)
    slope=(end-start)/12
    cliff=mark(db.get(27,([],))[0],x,y,all_touched=True)
    profile=np.clip((slope-.46)*1.83,0,1)*(end>6.8)*supported
    scarp=np.maximum(profile,np.float32(cliff))
    scarp=np.maximum(scarp,.72*rock)
    scarp=cv2.dilate(scarp,np.ones((3,3),'u1'))
    scarp=np.maximum(scarp*.67,cv2.GaussianBlur(scarp.astype('f4'),(11,11),1.57))
    strength=np.uint8(255*np.minimum(1,scarp))
    kinds=np.select([built,rock,shingle,marsh,beach,wood,land,strand],
                    [6,4,2,3,1,7,8,9],0).astype('u1')
    allow=(a<255)&(b>1)
    # Also cover the escarpment above a narrow bay when the actual cliff
    # line is inland from the beach. Exclude quarries further inland.
    extension=cv2.dilate(np.uint8(a<255),np.ones((29,29),'u1'))
    kinds[~allow]=0;strength[(extension==0)|(b<=1)]=0
    # At cliff crests the interpolated normal on alternating terrain
    # triangles can put long strips of grass down a near-vertical face.
    # Encode local high ground instead of a ground-cover class on the
    # steep side. Preserve the original port, road and woodland classes.
    peak=cv2.dilate(np.where(known,g,0).astype('f4'),np.ones((5,5),'u1'))
    crest=(strength>13)&(peak>7.)&(kinds!=6)&(kinds!=7)&(kinds!=8)&(kinds!=3)&(peak>start+5.)
    kinds[crest]=np.uint8(np.clip(np.rint(peak[crest])+16,17,255))
    return np.dstack([a,b,strength,kinds])
def encode(a):
    seq=[]
    for n in range(4):
        x=P-12+(n%2)*1000;y=P-12+n//2*1000
        q=a[y:y+1024,x:x+1024]
        if (np.all(q[:,:,0]==255)or np.all(q[:,:,1]==1))and not np.any(q[:,:,2]):seq.append(b'')
        else:seq.append(zlib.compress(q[::-1].tobytes(),5))
    return seq
def readfile(p):
    raw=p.read_bytes();tag,x,y,*sizes=HEADER.unpack_from(raw)
    assert p.stem==name(x,y) and tag==b'OSTIDE01'and len(raw)==HEADER.size+sum(sizes)and any(sizes)
    a=HEADER.size
    for size in sizes:
        if size:
            data=zlib.decompress(raw[a:a+size])
            assert len(data)==1024**2*4
            q=np.frombuffer(data,'u1').reshape(-1,4)
            assert np.all(q[:,1]>=q[:,0]) and not np.any((q[:,3]>9)&(q[:,3]<=16))
            yield q.reshape(1024,1024,4)[::-1]
        else:yield None
        a+=size
def one(args):
    x,y,dest,recipe,trial=args
    key=name(x,y);out=dest/(key+'.tide');note=SRC/'shelf'/dest.parent.name/(key+'.json')
    if not trial and note.exists():
        old=json.loads(note.read_text())
        if old.get('version')==recipe and old['bytes']==(out.stat().st_size if out.is_file()else 0):return old
    # Inspect the compact national sea mask before opening all vectors.
    near=cover(x-PAD,y-PAD,516,516,24)==0
    result=None
    if near.any() and not near.all():
        db,_=read(HOME/'layers',x,y)
        data=landuse.read(x-PAD,y-PAD,x+12000+PAD,y+12000+PAD)
        result=block(x,y,db,data)
    parts=encode(result)if result is not None else []
    n=sum(bool(t)for t in parts)
    if n:
        write(out,HEADER.pack(b'OSTIDE01',x,y,*map(len,parts))+b''.join(parts))
        if trial:assert sum(1 for z in readfile(out)if z is not None)==n
    elif out.exists():raise RuntimeError(('stale shelf',str(out)))
    info=dict(key=key,version=recipe,parts=n,bytes=out.stat().st_size if n else 0)
    write(note,json.dumps(info).encode());return info
def countfile(p):return (sum(1 for z in readfile(p)if z is not None),p.stat().st_size)
def run():
    p=argparse.ArgumentParser();p.add_argument('--trial',action='store_true');p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--only',nargs='+');p.add_argument('--verify',action='store_true')
    a=p.parse_args();dest=ROOT/('stage'if a.trial else 'pack')/'Surface';dest.mkdir(parents=True,exist_ok=True)
    (SRC/'shelf'/dest.parent.name).mkdir(parents=True,exist_ok=True)
    recipe=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()[:20]
    targets=sorted(full)
    if a.only:targets=[tuple(map(int,k.split('_')))for k in a.only]
    if not a.trial and not a.only and not a.verify:
        missing=[p for p in areas|original if not path(*p).is_file()]
        if missing:raise RuntimeError(('missing relief',len(missing),missing[:5]))
    t=time.monotonic()
    with ProcessPoolExecutor(a.jobs)as pool:
        if not a.verify:
            for i,b in enumerate(pool.map(one,[(x,y,dest,recipe,a.trial)for x,y in targets]),1):
                if a.trial or i%90==0:stamp('shelf',i,'/',len(targets),b['key'],b['parts'],b['bytes'],round(time.monotonic()-t,2))
        files=sorted(dest.glob('*.tide'))
        summary=list(pool.map(countfile,files))
    stamp('verified',len(files),'areas',sum(i for i,n in summary),'sections',sum(n for i,n in summary),'bytes')
if __name__=='__main__':run()
