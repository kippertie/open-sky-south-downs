"""Deduplicate regional OSM evidence and publish a compact R-tree index."""
from __future__ import annotations
import argparse,json,math,sqlite3
from pathlib import Path
import shapely as sh
SCHEMA='''PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=MEMORY;
CREATE TABLE feature(id INTEGER PRIMARY KEY,kind TEXT NOT NULL,subtype TEXT NOT NULL,geometry BLOB NOT NULL,attributes TEXT NOT NULL,min_e REAL NOT NULL,min_n REAL NOT NULL,max_e REAL NOT NULL,max_n REAL NOT NULL);
CREATE VIRTUAL TABLE bounds USING rtree(id,min_e,max_e,min_n,max_n); CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;'''
def build(raw,dest):
 dest=Path(dest);dest.parent.mkdir(parents=True,exist_ok=True);tmp=dest.with_suffix('.partial');tmp.unlink(missing_ok=True);db=sqlite3.connect(tmp);db.executescript(SCHEMA)
 seen={};stats={'regions':0,'source_features':0,'unique_osm_features':0,'unique_geometries':0,'by_kind':{},'by_subtype':{}}
 for p in sorted(Path(raw).glob('*.sqlite3')):
  stats['regions']+=1
  with sqlite3.connect(p.resolve().as_uri()+'?mode=ro&immutable=1',uri=True) as src:
   for uid,ver,k,s,g,a in src.execute('select uid,version,kind,subtype,geom,attrs from f'):
    stats['source_features']+=1;old=seen.get(uid)
    if old is None or ver>old[0]:seen[uid]=(ver,k,s,g,a)
 stats['unique_osm_features']=len(seen);geoms={}
 for uid,(ver,k,s,g,a) in seen.items():
  # Exact geometry duplicates within a semantic class collapse; prefer richer attrs.
  key=(k,s,g);old=geoms.get(key)
  if old is None or len(a)>len(old[1]):geoms[key]=(uid,a)
 for (k,s,g),(uid,a) in geoms.items():
  geom=sh.from_wkb(g);w,n,e,nn=geom.bounds
  if not all(map(math.isfinite,(w,n,e,nn))):continue
  cur=db.execute('insert into feature(kind,subtype,geometry,attributes,min_e,min_n,max_e,max_n) values(?,?,?,?,?,?,?,?)',(k,s,g,a,w,n,e,nn));i=cur.lastrowid;db.execute('insert into bounds values(?,?,?,?,?)',(i,w,e,n,nn));stats['unique_geometries']+=1;stats['by_kind'][k]=stats['by_kind'].get(k,0)+1;stats['by_subtype'][s]=stats['by_subtype'].get(s,0)+1
 db.execute('create index feature_kind on feature(kind,subtype)');db.executemany('insert into metadata values (?,?)',[('stats',json.dumps(stats,sort_keys=True)),('crs','EPSG:27700'),('source','49 cached local Geofabrik regional OSM extracts')]);db.commit();db.close();tmp.replace(dest);return stats
def main():
 p=argparse.ArgumentParser();p.add_argument('--raw',type=Path,default=Path('cache/roofs/holiday/raw'));p.add_argument('--out',type=Path,default=Path('cache/roofs/holiday/holiday.sqlite3'));a=p.parse_args();print(json.dumps(build(a.raw,a.out),sort_keys=True))
if __name__=='__main__':main()
