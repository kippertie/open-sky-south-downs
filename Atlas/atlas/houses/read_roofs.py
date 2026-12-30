"""Retain only physical building attributes and projected geometry.
No names, addresses, postcodes, occupant or owner fields are collected.
Identical OSM ways from overlapping extracts share one geometry.
"""
from pathlib import Path
from collections import defaultdict,Counter
from concurrent.futures import ProcessPoolExecutor
import argparse, os,zlib,struct,sys,time,re
import osmium
import numpy as np
import shapely as sh
from pyproj import Transformer
src=Path(os.environ['XC_CACHE'])
cache=src/'roofs'
vec=src/'vector'
root=cache/'osm'
P=osmium.geom.WKBFactory()
conv=Transformer.from_crs(4326,27700,always_xy=True)
CATEGORY={
    'no':0,'proposed':0,'construction':0,'demolished':0,'ruins':0,'ruin':0,'roof':0,
    'yes':1,'residential':2,'house':3,'bungalow':4,'detached':5,'semidetached_house':6,'semi_detached':6,
    'terrace':7,'apartments':8,'flats':8,'farmhouse':9,'cottage':10,'houseboat':0,
    'barn':11,'farm_auxiliary':11,'cowshed':11,'stable':11,'farm':11,'sty':11,
    'garage':12,'garages':12,'shed':13,'carport':13,'garden_shed':13,'hut':13,'greenhouse':14,
    'industrial':15,'warehouse':15,'factory':15,'hangar':15,'retail':16,'shop':16,'commercial':16,
    'supermarket':16,'office':16,'church':17,'cathedral':17,'civic':17,'hospital':17,'school':17,
    'static_caravan':18,'caravan':18,'chalet':18,'cabin':18
}
SHAPE={'flat':1,'gabled':2,'gable':2,'hipped':3,'half-hipped':3,'pyramidal':3,'skillion':4,'mansard':5,'gambrel':5}
WALL={'brick':1,'red_brick':1,'bricks':1,'stone':2,'limestone':2,'sandstone':2,'flint':2,'local_stone':2,'granite':2,
      'plaster':3,'render':3,'stucco':3,'painted':3,'concrete':3,'timber':4,'wood':4,'half-timbered':4,
      'metal':5,'steel':5,'glass':6}
COVER={'slate':1,'stone':1,'tile':2,'tiles':2,'roof_tiles':2,'concrete':2,'terracotta':2,'clay':2,
       'thatch':3,'thatched':3,'tar_paper':4,'asphalt':4,'metal':5,'steel':5,'lead':5,'zinc':5,'glass':6}
ROW=struct.Struct('<q7BI')
HEAD=struct.Struct('<I')
def dims(t,k,m=1):
    a=t.get(k)
    if not a:return 0
    try:return max(0,min(255,round(float(a.rstrip(' m'))*m)))
    except (ValueError,OverflowError):return 0
def save(folder,items):
    if not items:return 0
    lines=sh.from_wkb([g for _,g in items],on_invalid='ignore')
    a=sh.transform(lines,conv.transform,interleaved=False)
    b=sh.bounds(a)
    ok=np.isfinite(b).all(1)&((b[:,2]-b[:,0])>1.5)&((b[:,3]-b[:,1])>1.5)&((b[:,2]-b[:,0])<500)&((b[:,3]-b[:,1])<500)
    good=np.nonzero(ok)[0];lines=a[good];b=b[good]
    lengths=sh.get_num_coordinates(lines)
    parts=sh.get_coordinates(lines)
    start=np.cumsum(lengths)-lengths
    ix=(np.floor((b[:,:2]-[64000,-4200]-155)/12000).astype(int))
    jx=(np.floor((b[:,2:]-[64000,-4200]+155)/12000).astype(int))
    bins=defaultdict(bytearray)
    for i,k in enumerate(good.tolist()):
        n=int(lengths[i])
        if n<4:continue
        q=parts[start[i]:start[i]+n]
        # Decimetre quantisation preserves mapped party walls and narrow alleys.
        buf=ROW.pack(*items[k][0],n)+np.rint(q*10).astype('<i4').tobytes()
        for j in range(ix[i,1],jx[i,1]+1):
            for u in range(ix[i,0],jx[i,0]+1):
                bins[u*12000+64000,j*12000-4200]+=buf
    for (x,y),v in bins.items():
        c=zlib.compress(v,2)
        with (folder/f'{x}_{y}.bld').open('ab')as f:
            f.write(HEAD.pack(len(c)));f.write(c)
    items.clear()
    return len(good)
def collect(path):
    tag=path.name.split('.')[0];dest=root/tag
    if dest.is_dir():return
    # A new temporary location for each incomplete attempt. Only a complete
    # county is eligible for geometry queries.
    temp=root/(tag+f'.{os.getpid()}.partial')
    temp.mkdir(parents=True)
    t0=time.monotonic()
    proc=osmium.FileProcessor(str(path),osmium.osm.NODE|osmium.osm.WAY).with_locations()
    proc.with_filter(osmium.filter.KeyFilter('building'))
    items=[];cnt=Counter();invalid=0;total=0
    for obj in proc:
        if not obj.is_way() or len(obj.nodes)<4 or not obj.is_closed():continue
        t=obj.tags
        k=CATEGORY.get(t.get('building'),1)
        if k==0 or t.get('location')=='underground' or t.get('demolished')=='yes':continue
        try:data=bytes.fromhex(P.create_linestring(obj))
        except (osmium.InvalidLocationError,RuntimeError,ValueError):invalid+=1;continue
        row=(obj.id,k,dims(t,'building:levels'),dims(t,'height',5),dims(t,'roof:height',10),
             SHAPE.get(t.get('roof:shape'),0),WALL.get(t.get('building:material'),0),COVER.get(t.get('roof:material'),0))
        items.append((row,data));cnt[k]+=1
        if len(items)>=20000:total+=save(temp,items)
    total+=save(temp,items)
    temp.rename(dest)
    print(tag,round(time.monotonic()-t0,2),total,'outlines',invalid,'invalid',dict(cnt),flush=True)
def read(x,y):
    corners=[];groups=[];info=[];seen=set()
    for p in sorted(root.glob(f'*/{x}_{y}.bld')):
        if p.parent.name.endswith('.partial'):continue
        with p.open('rb')as f:
            while size:=f.read(4):
                data=zlib.decompress(f.read(HEAD.unpack(size)[0]));i=0
                while i<len(data):
                    row=ROW.unpack_from(data,i);i+=ROW.size
                    n=row[-1]
                    if row[0] not in seen:
                        seen.add(row[0])
                        corners.append(np.frombuffer(data,dtype='<i4',offset=i,count=n*2).reshape(n,2))
                        info.append(row[1:-1]);groups.append(n)
                    i+=n*8
                assert i==len(data)
    if not info:return np.empty(0,object),np.zeros((0,7),'u1')
    rings=sh.linearrings(np.concatenate(corners)*.1,indices=np.repeat(np.arange(len(groups)),groups))
    g=sh.polygons(rings)
    bad=~sh.is_valid(g)
    if bad.any():g[bad]=sh.buffer(g[bad],0.)
    ok=(sh.area(g)>8)&(sh.area(g)<90000)&(sh.get_type_id(g)==3)
    return g[ok],np.asarray(info,dtype='u1')[ok]
if __name__=='__main__':
    names='dorset isle-of-wight hampshire west-sussex wiltshire kent gloucestershire berkshire oxfordshire wales east-sussex'.split()
    def rank(a):
        name=a.name.split('.')[0]
        return (names.index(name)if name in names else 1000,a.stat().st_size)
    files=sorted(vec.glob('*.osm.pbf'),key=rank)
    assert len(files)==49
    with ProcessPoolExecutor(3)as pool:list(pool.map(collect,files))
