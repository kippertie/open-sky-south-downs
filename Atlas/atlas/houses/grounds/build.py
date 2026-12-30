"""Merge anonymous rectangle records from regional ground surveys."""
from __future__ import annotations
import argparse, math, sqlite3
from pathlib import Path
SCHEMA='''PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=MEMORY; CREATE TABLE rect(id INTEGER PRIMARY KEY,e INTEGER,n INTEGER,angle INTEGER,length INTEGER,width INTEGER,kind INTEGER,material INTEGER,UNIQUE(e,n,angle,length,width,kind,material)); CREATE VIRTUAL TABLE bounds USING rtree(id,min_e,max_e,min_n,max_n); CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT) WITHOUT ROWID;'''
def bbox(r):
 e,n,ang,l,w,kind,mat=r;theta=math.radians(ang/100);hl=l/20;hw=w/20
 ex=abs(math.cos(theta))*hl+abs(math.sin(theta))*hw;ny=abs(math.sin(theta))*hl+abs(math.cos(theta))*hw
 return (e/10-ex,e/10+ex,n/10-ny,n/10+ny)
def build(raw,dest):
 dest=Path(dest);tmp=dest.with_suffix('.part');tmp.unlink(missing_ok=True);db=sqlite3.connect(tmp);db.executescript(SCHEMA)
 stats={'source_rects':0,'unique_rects':0,'regions':0}
 for p in sorted(Path(raw).glob('*.sqlite3')):
  stats['regions']+=1;src=sqlite3.connect(p.resolve().as_uri()+'?mode=ro&immutable=1',uri=True)
  for row in src.execute('select e,n,angle,length,width,kind,material from rect'):
   stats['source_rects']+=1
   cur=db.execute('insert or ignore into rect(e,n,angle,length,width,kind,material) values(?,?,?,?,?,?,?)',row)
   if cur.rowcount:
    i=cur.lastrowid;db.execute('insert into bounds values(?,?,?,?,?)',(i,*bbox(row)));stats['unique_rects']+=1
  src.close()
 db.execute('create index rect_kind on rect(kind)')
 db.executemany('insert into metadata values (?,?)',[(k,str(v)) for k,v in stats.items()]);db.commit();db.close();tmp.replace(dest);return stats
def main():
 p=argparse.ArgumentParser();p.add_argument('raw',type=Path);p.add_argument('destination',type=Path);a=p.parse_args();print(build(a.raw,a.destination))
if __name__=='__main__':main()
