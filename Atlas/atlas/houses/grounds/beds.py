"""Public-space and residential ground masks in the simulator's 2 m grid.

Each page owns its eight-metre survey apron. Use mapped areas to distinguish
residential ground, gardens, greens, paving, gravel and churchyards. Leave
the exact shapes of inferred household gardens to the fitted plans.
"""
from ...terrain import SRC,full,write,stamp,name
from ... import landuse
from ...monuments import greens
from concurrent.futures import ProcessPoolExecutor,as_completed
from rasterio.features import rasterize
from affine import Affine
from pathlib import Path
import argparse,struct,time,zlib
import shapely as sh
import numpy as np
BASE=SRC.parent
HDR=struct.Struct('<8sii400I')
# Current geometry around the mapped cross, the opposing street frontages,
# churchyard paths, side roads and parking area at Corfe. This is a visual
# interpretation of the open paved surface, not a land title or kerb survey.
CORFE=sh.Polygon([(396017,82091),(396024,82090),(396051,82103),
                  (396061,82109),(396068,82090),(396062,82085),
                  (396041,82079),(396036,82078),(396026,82069),
                  (396021,82065)])
def layers(bounds):
    use=landuse.read(*bounds)
    civic=greens.read(*bounds,kinds=('public_square','village_green','churchyard','cemetery','pedestrian_area'))
    groups={}
    for r in civic:
        poly=r['geometry']
        if poly.area<12:continue
        groups.setdefault(r['kind'],[]).append(poly)
    if CORFE.intersects(sh.box(*bounds)):groups.setdefault('public_square',[]).append(CORFE)
    # Large designations first. Small areas of paving over greens are
    # significant on a low pass. Never turn a whole town centre to concrete
    # when only an isolated name node is recorded for the town square.
    for code,kinds in [(1,['residential']),(0,['woodland','wetland','commercial','retail',
           'industrial','water','farmyard','orchard','farmland','allotments','airfield',
           'sports','pitch','railway','construction','quarry','power','storage','port']),
           (8,['construction']),(9,['farmyard']),(2,['garden']),(3,['_village_green']),(7,['_churchyard','_cemetery']),
           (4,['footway','paved','_pedestrian_area']),(5,['gravel']),(6,['_public_square']),
           (10,['parking']),(0,['water','road'])]:
        for k in kinds:
            items=groups.get(k[1:],[]) if k.startswith('_')else use.get(k,[])
            for g in items:
                if not g.is_empty and g.area>5.:yield g,code
def mask(x,y):
    extent=x-8,y-8,x+12008,y+12008
    values=list(layers(extent))
    if not any(k for g,k in values):return None
    # Use grid-aligned binning in British National Grid metres, south first.
    return rasterize(values,out_shape=(6008,6008),transform=Affine(2,0,x-8,0,2,y-8),dtype='uint8')
def sheet(x,y):
    a=mask(x,y)
    out=bytearray();sizes=[];tot=np.zeros(11,np.int64)
    for k in range(400):
        i,j=k%20*300,k//20*300
        if a is None or (502000<=x+2*i<526000 and 108000<=y+2*j<117000):
            sizes.append(0);continue
        patch=a[j:j+308,i:i+308]
        if not patch.any():sizes.append(0);continue
        blob=zlib.compress(patch.tobytes(),5)
        sizes.append(len(blob));out.extend(blob)
        tot+=np.bincount(patch[4:-4,4:-4].ravel(),minlength=11)
    data=HDR.pack(b'OSBED001',x,y,*sizes)+out
    return data,tot[1:].tolist()
def check(blob,x,y):
    sig,u,v,*sizes=HDR.unpack_from(blob)
    assert sig==b'OSBED001'and(u,v)==(x,y) and HDR.size+sum(sizes)==len(blob)
    assert max(sizes)<=308**2+256
    n=HDR.size
    for k in sizes:
        if not k:continue
        q=np.frombuffer(zlib.decompress(blob[n:n+k]),'u1')
        assert len(q)==308**2 and 1<=q.max()<=10
        n+=k
    return sum(s!=0 for s in sizes)
def job(t,dst,verify):
    p=dst/(name(*t)+'.beds')
    if verify:
        data=p.read_bytes();totals=[]
    else:data,totals=sheet(*t)
    n=check(data,*t)
    if not verify:write(p,data)
    return n,len(data),totals
def run():
    p=argparse.ArgumentParser()
    p.add_argument('--jobs',type=int,default=3);p.add_argument('--trial',action='store_true')
    p.add_argument('--only',nargs='+');p.add_argument('--verify',action='store_true')
    q=p.parse_args()
    dst=BASE/('stage' if q.trial else 'pack')/'Houses'
    dst.mkdir(exist_ok=True,parents=True)
    seq=sorted(full)if not q.trial else [tuple(map(int,t.stem.split('_')))for t in sorted(dst.glob('*.roof'))]
    if q.only:seq=[tuple(map(int,s.split('_')))for s in q.only]
    assert set(seq)<=full
    size=n=0;stats=np.zeros(10,np.int64)
    start=time.monotonic()
    with ProcessPoolExecutor(q.jobs)as pool:
        tasks={pool.submit(job,t,dst,q.verify):t for t in seq}
        for i,f in enumerate(as_completed(tasks)):
            k,s,totals=f.result()
            size+=s;n+=k
            if totals:stats+=totals
            if (i+1)%50==0 or i<3 or i+1==len(seq):stamp(i+1,len(seq),'pages',n,'MB',round(size/1e6,2),'s',round(time.monotonic()-start,1))
    if not q.verify:stamp('ground control km²',(stats*4e-6).round(2))
if __name__=='__main__':run()

