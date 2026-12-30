"""Match elevated paths and roads at grade to the local railway.
Only the small set of intersecting road segments and raised paths is
cached. The 12 km layer packets also cover the original flying area.
"""
from pathlib import Path
from collections import Counter,defaultdict
from concurrent.futures import ProcessPoolExecutor
import struct,zlib,time,json,os
import numpy as np
import shapely as sh
from ..land import block
from ...terrain import HOME,full,stamp,write,SRC
from .survey import RailIndex,on_ground
folder=SRC/'monuments/rail'
out=folder/'access.json'
row=struct.Struct('<qBBfI')
def records(src):
    with src.open('rb') as f:
        while size:=f.read(4):
            raw=zlib.decompress(f.read(struct.unpack('<I',size)[0]))
            pos=0
            while pos<len(raw):
                i,k,flags,width,n=row.unpack_from(raw,pos)
                pos+=18
                if 1<=k<=15 and not flags&2 and ((k>8 and flags&4)or(k<=9 and not flags&4)):
                    yield i,k,flags,width,raw[pos:pos+n]
                pos+=n
            assert pos==len(raw)
def scan(arg):
    srcs,places=arg
    links={};roads={}
    for src in srcs:
        for i,k,t,w,data in records(src):
            if t&4:links[i]=(data,k,w)
            elif places:roads[i]=(data,k,w)
    paths=[]
    if links:
        v=sh.from_wkb([r[0] for r in links.values()])
        for (i,(_,k,w)),g in zip(links.items(),v):
            if not 4.8<=g.length<=135. or g.geom_type!='LineString':continue
            paths.append((i,k,round(w,2),list(g.coords)))
    pts=[]
    if roads:
        xy=sh.points([[x,y]for i,x,y in places])
        v=sh.from_wkb([r[0]for r in roads.values()])
        tree=sh.STRtree(v)
        indices=tree.query(xy,predicate='dwithin',distance=1.8)
        ids=list(roads)
        for a,b in indices.T:
            p=v[b]
            if p.geom_type!='LineString':continue
            uid=ids[b]
            g=p.project(xy[a]);l=p.length
            lo=p.interpolate(max(0.,g-7.)).coords[0];hi=p.interpolate(min(l,g+7.)).coords[0]
            if np.hypot(lo[0]-hi[0],lo[1]-hi[1])<2.61:continue
            i,k,w=roads[uid]
            pts.append((places[a][0],uid,k,round(w,2),lo,hi))
    return paths,pts
def main():
    crossings=defaultdict(list)
    with RailIndex()as db:
        for f in db.query((65300,0,693000,1001000),kinds=('level_crossing',),states='active',surface_only=True,exact=False):
            if f.geometry.geom_type!='Point' or not on_ground(f):continue
            c=f.geometry.coords[0];crossings[block(*c)].append((f.uid,*c))
    grouped=defaultdict(list)
    for p in sorted((HOME/'layers').glob('osm_*/*.z')):
        if p.parent.name.endswith('.new'):continue
        xy=tuple(map(int,p.stem.split('_')))
        if xy in full:grouped[xy].append(p)
    alljobs=[(v,crossings[xy])for xy,v in grouped.items()]
    paths={};points=defaultdict(list)
    stamp('links',len(grouped),'crossings',sum(map(len,crossings.values())))
    with ProcessPoolExecutor(max_workers=2)as pool:
        for i,(a,b)in enumerate(pool.map(scan,alljobs,chunksize=4)):
            for uid,*rest in a:paths[uid]=rest
            for uid,*rest in b:points[uid].append(rest)
            if i%211==210:stamp('linked',i+1,len(paths),len(points))
    write(out,json.dumps(dict(paths=paths,level=points),separators=(',',':')).encode())
    stamp('path bridges',len(paths),'road crossings',len(points),out.stat().st_size)
if __name__=='__main__':main()
