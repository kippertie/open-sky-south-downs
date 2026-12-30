"""Extract domestic ground details from existing cached regional OSM PBFs.
Only BNG rectangle geometry and compact class codes are retained.
"""
from __future__ import annotations
import argparse, math, re, sqlite3, time
from collections import Counter
from pathlib import Path
import numpy as np
import osmium
import shapely as sh
from pyproj import Transformer
from atlas.houses import read_roofs as roofs
PROJECT=Transformer.from_crs(4326,27700,always_xy=True); FACTORY=osmium.geom.WKBFactory()
SCHEMA='''PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=MEMORY; CREATE TABLE rect(e INTEGER,n INTEGER,angle INTEGER,length INTEGER,width INTEGER,kind INTEGER,material INTEGER);'''
def number(text):
    m=re.match(r'^\s*(\d+(?:\.\d+)?)\s*(?:m)?\s*$',text or '')
    return float(m.group(1)) if m else 0.0
_HOME_TREE = None
_HOME_POLYS = np.empty(0, dtype=object)
def load_homes(region):
    global _HOME_TREE, _HOME_POLYS
    polys=[]
    for path in sorted((roofs.root/region).glob('*.bld')):
        try:x,y=map(int,path.stem.split('_'))
        except ValueError:continue
        g,info=roofs.read(x,y)
        if len(info):polys.extend(g[(info[:,0]>=2)&(info[:,0]<=10)])
    _HOME_POLYS=np.asarray(polys,dtype=object)
    _HOME_TREE=sh.STRtree(_HOME_POLYS) if len(_HOME_POLYS) else None
def near_house(geom,distance):
    if _HOME_TREE is None:return False
    ix=_HOME_TREE.query(geom.buffer(distance))
    return bool(len(ix) and np.any(sh.distance(_HOME_POLYS[ix],geom)<=distance))
def surface_code(v):
    v=(v or '').lower()
    if v in {'asphalt','paved','concrete','paving_stones','tarmac','sett','brick'}:return 1
    if v in {'gravel','fine_gravel','compacted','chipseal','stone','pebblestone'}:return 2
    if v in {'dirt','earth','ground','soil','unpaved','grass','grass_paver'}:return 3
    return 0
def rectangles(geom,width,kind,material):
    if geom.geom_type!='LineString' or geom.length<.35:return []
    xy=sh.get_coordinates(sh.segmentize(geom,8.0)); out=[]
    for a,b in zip(xy[:-1],xy[1:]):
        dx,dy=b-a; length=float(math.hypot(dx,dy))
        if length<.3:continue
        e,n=(a+b)*.5; angle=math.degrees(math.atan2(dy,dx))%180
        out.append((round(e*10),round(n*10),round(angle*100)%18000,round(length*10),round(width*10),kind,material))
    return out
def extract(job):
    pbf,out=job; out=Path(out); region=pbf.name.removesuffix('.osm.pbf');dest=out/(region+'.sqlite3')
    if dest.exists():return region,'reused',0,{}
    tmp=dest.with_suffix('.part');tmp.unlink(missing_ok=True);db=sqlite3.connect(tmp);db.executescript(SCHEMA)
    region=pbf.name.removesuffix('.osm.pbf');load_homes(region)
    counts=Counter();rows=[];seen=set();clock=time.monotonic()
    proc=osmium.FileProcessor(str(pbf),osmium.osm.NODE|osmium.osm.WAY).with_locations().with_filter(osmium.filter.KeyFilter('natural','entrance','barrier','highway','service'))
    for obj in proc:
        t=obj.tags;kind=material=0
        if obj.is_node():
            if t.get('natural')=='tree':kind=4
            elif t.get('barrier') in ('gate','swing_gate','lift_gate') or t.get('entrance') in ('gate','yes','service','home','main'):kind=3 if t.get('barrier') or t.get('entrance')=='gate' else 2
            else:continue
        else:
            if len(obj.nodes)<2 or t.get('area')=='yes' or t.get('tunnel','no')!='no' or t.get('bridge','no')!='no':continue
            if t.get('highway')=='driveway' or t.get('service')=='driveway':kind=1
            else:continue
            material=surface_code(t.get('surface'))
        try:
            raw=FACTORY.create_point(obj) if obj.is_node() else FACTORY.create_linestring(obj)
            geom=sh.transform(sh.from_wkb(bytes.fromhex(raw)),PROJECT.transform,interleaved=False)
        except (RuntimeError,ValueError,osmium.InvalidLocationError,sh.errors.GEOSException):counts['bad_geometry']+=1;continue
        if geom.is_empty or not np.isfinite(sh.bounds(geom)).all():counts['bad_geometry']+=1;continue
        if kind==4:
            if not near_house(geom,35.):continue
            rows.append((round(sh.get_x(geom)*10),round(sh.get_y(geom)*10),0,30,30,4,0));counts['tree']+=1
        elif kind in (2,3):
            if not near_house(geom,8.):continue
            rows.append((round(sh.get_x(geom)*10),round(sh.get_y(geom)*10),0,12,12,kind,0));counts['gate' if kind==3 else 'entrance']+=1
        else:
            if geom.length>250 or not near_house(geom,35.):continue
            width=max(1.5,min(6.,number(t.get('width')) or 2.8)); made=rectangles(geom,width,kind,material)
            rows.extend(made);counts['driveway_lines']+=1;counts['driveway_rects']+=len(made)
        if len(rows)>=10000:
            batch=[]
            for r in rows:
                if r not in seen:seen.add(r);batch.append(r)
            db.executemany('INSERT INTO rect VALUES (?,?,?,?,?,?,?)',batch);rows.clear()
    batch=[]
    for r in rows:
        if r not in seen:seen.add(r);batch.append(r)
    if batch:db.executemany('INSERT INTO rect VALUES (?,?,?,?,?,?,?)',batch)
    db.execute('CREATE INDEX rect_en ON rect(e,n)');db.commit();db.close();tmp.replace(dest)
    return region,'built',round(time.monotonic()-clock,1),dict(counts)
def main():
    p=argparse.ArgumentParser();p.add_argument('vector',type=Path);p.add_argument('cache',type=Path);p.add_argument('--jobs',type=int,choices=(1,2),default=2);p.add_argument('--region',action='append');a=p.parse_args();files=sorted(a.vector.glob('*.osm.pbf'))
    if a.region:
        want=set(a.region);files=[f for f in files if f.name.removesuffix('.osm.pbf') in want]
        if len(files)!=len(want):p.error('unknown regional extract stem')
    a.cache.mkdir(parents=True,exist_ok=True)
    if a.jobs==1:
        for f in files:print(*extract((f,a.cache)),flush=True)
    else:
        from concurrent.futures import ProcessPoolExecutor,as_completed
        with ProcessPoolExecutor(a.jobs) as pool:
            futures=[pool.submit(extract,(f,a.cache)) for f in files]
            for f in as_completed(futures):print(*f.result(),flush=True)
if __name__=='__main__':main()
