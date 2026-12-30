"""Restartable regional extraction from the already cached OSM PBFs."""
from __future__ import annotations
import argparse, hashlib, json, math, os, sqlite3
from collections import Counter
from pathlib import Path
import osmium
import shapely as sh
from pyproj import Transformer
from .tags import classify,attributes
P=Transformer.from_crs(4326,27700,always_xy=True); FACTORY=osmium.geom.WKBFactory()
SCHEMA='''PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; CREATE TABLE f(uid TEXT PRIMARY KEY,version INT,kind TEXT,subtype TEXT,geom BLOB,attrs TEXT) WITHOUT ROWID; CREATE TABLE meta(k TEXT PRIMARY KEY,v TEXT) WITHOUT ROWID;'''
def compact(v): return json.dumps(v,sort_keys=True,separators=(',',':'))
def run(src,out,force=False):
 out=Path(out); out.mkdir(parents=True,exist_ok=True); dest=out/(src.stem+'.sqlite3')
 desc={'size':src.stat().st_size,'mtime_ns':src.stat().st_mtime_ns,'code':hashlib.sha256(Path(__file__).read_bytes()+Path(__file__).with_name('tags.py').read_bytes()).hexdigest()}
 if dest.exists() and not force:
  try:
   with sqlite3.connect(dest) as d:
    old=dict(d.execute('select k,v from meta'))
   if old.get('descriptor')==compact(desc): return src.stem,'reused',json.loads(old['counts'])
  except sqlite3.Error: pass
 tmp=dest.with_suffix('.partial');tmp.unlink(missing_ok=True); counts=Counter(); batch=[]
 db=sqlite3.connect(tmp);db.executescript(SCHEMA)
 flt=osmium.filter.TagFilter(('landuse','farmyard'),('landuse','farmland'),('landuse','vineyard'),('landuse','greenhouse_horticulture'),('building','barn'),('building','farm_auxiliary'),('building','stable'),('building','cowshed'),('building','sty'),('building','pigsty'),('building','poultry_house'),('building','farm'),('building','greenhouse'),('building','silo'),('building','farmhouse'),('building','oast_house'),('building','livestock'),('building','sheepfold'),('building','cattle_shed'),('building','slurry_tank'),('building:use','barn'),('building:use','farm_auxiliary'),('building:use','stable'),('building:use','cowshed'),('man_made','silo'),('man_made','storage_tank'),('man_made','slurry_tank'),('man_made','bunker_silo'),('amenity','slurry_tank'))
 proc=osmium.FileProcessor(src,thread_pool=osmium.io.ThreadPool(1)).with_locations('flex_mem').with_areas(flt).with_filter(osmium.filter.EntityFilter(osmium.osm.NODE|osmium.osm.AREA)).with_filter(flt)
 for obj in proc:
  t=obj.tags; area=obj.is_area()
  if not area and not obj.is_node(): continue
  typed=classify(t,area)
  if not typed: continue
  kind,sub=typed
  if kind in {'building','farmyard','farmland','vineyard'} and not area: continue
  try:
   if area:
    g=sh.transform(sh.from_wkb(FACTORY.create_multipolygon(obj)),P.transform,interleaved=False)
    if not g.is_valid:g=sh.make_valid(g,method='structure',keep_collapsed=False)
    if g.geom_type=='GeometryCollection':g=sh.union_all([x for x in g.geoms if x.geom_type in ('Polygon','MultiPolygon')])
    if g.geom_type not in ('Polygon','MultiPolygon') or not .8<=g.area<=1_500_000 or max(g.bounds[2]-g.bounds[0],g.bounds[3]-g.bounds[1])>5000: counts['out_of_scope_geometry']+=1;continue
   else:
    if not obj.location.valid():continue
    e,n=P.transform(obj.location.lon,obj.location.lat);g=sh.Point(round(e,1),round(n,1))
   if g.is_empty or not all(map(math.isfinite,g.bounds)):continue
   g=sh.normalize(sh.set_precision(g,.1))
   uid=f"n{obj.id}" if obj.is_node() else f"{'w' if obj.from_way() else 'r'}{obj.orig_id()}"
   batch.append((uid,obj.version,kind,sub,sh.to_wkb(g,byte_order=1),compact(attributes(t))))
   counts[kind]+=1
   if len(batch)>=3000: db.executemany('INSERT INTO f VALUES (?,?,?,?,?,?) ON CONFLICT(uid) DO UPDATE SET version=excluded.version,kind=excluded.kind,subtype=excluded.subtype,geom=excluded.geom,attrs=excluded.attrs WHERE excluded.version>f.version',batch);batch.clear()
  except (ValueError,RuntimeError,osmium.InvalidLocationError,sh.errors.GEOSException):counts['bad_geometry']+=1
 if batch: db.executemany('INSERT INTO f VALUES (?,?,?,?,?,?) ON CONFLICT(uid) DO UPDATE SET version=excluded.version,kind=excluded.kind,subtype=excluded.subtype,geom=excluded.geom,attrs=excluded.attrs WHERE excluded.version>f.version',batch)
 counts['raw_unique']=db.execute('select count(*) from f').fetchone()[0]
 db.executemany('insert into meta values (?,?)',[('descriptor',compact(desc)),('counts',compact(counts)),('snapshot',str(proc.header.get('osmosis_replication_timestamp') or 'unknown'))]);db.commit();db.close();tmp.replace(dest)
 return src.stem,'built',dict(counts)
def main():
 p=argparse.ArgumentParser();p.add_argument('--vector',type=Path,default=Path('cache/vector'));p.add_argument('--out',type=Path,default=Path('cache/roofs/agriculture/raw'));p.add_argument('--jobs',type=int,choices=(1,2),default=2);p.add_argument('--force',action='store_true');a=p.parse_args();files=sorted(a.vector.glob('*.osm.pbf'))
 if a.jobs==1:
  for f in files:print(run(f,a.out,a.force),flush=True)
 else:
  from concurrent.futures import ProcessPoolExecutor,as_completed
  with ProcessPoolExecutor(a.jobs) as pool:
   for fut in as_completed([pool.submit(run,f,a.out,a.force) for f in files]):print(fut.result(),flush=True)
if __name__=='__main__':main()
