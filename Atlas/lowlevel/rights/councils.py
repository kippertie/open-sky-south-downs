"""Reconcile council routes with roads, OSM trails and surveyed exclusions.
Inputs are eight council datasets via ROWMaps, OGL v3, see licence notes
in the supplied credits. Use only the geometry and broad route category.
Runs from source root. Output uses local BNG metres, not RFC 7946 geography.
"""
import argparse, collections, csv, hashlib, json, sys, struct, zlib
from pathlib import Path
import numpy as np
import pyproj, shapely as sh
from concurrent.futures import ThreadPoolExecutor
from functools import partial
from shapely.ops import substring
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'footways'))
from bake import layers as osm, pages, blocks
project=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
def load_blocks(root,x,y):
    keep={k for k in range(1,23)}|{25,40,41,42,43,44,45,46,71,72,73,74,75,76,77}
    art=collections.defaultdict(list)
    for path in sorted(root.glob(f'*/{x}_{y}.z')):
        if not path.parent.name.startswith(('osm_','os_')):continue
        with path.open('rb') as f:
            while n:=f.read(4):
                raw=zlib.decompress(f.read(struct.unpack('<I',n)[0])); p=0
                while p<len(raw):
                    ident,k,flags,width,length=struct.unpack_from('<qBBfI',raw,p);p+=18
                    if k in keep:art[k].append(raw[p:p+length])
                    p+=length
    def get(keys):
        return sh.from_wkb([g for k in keys for g in art[k]])
    return get([*range(1,20),76,77]),get([21,22,40,41,42,43,44,45,46,71,72,73,75]),get([25,74])
def hits(points,lines,d):
    z=np.zeros(len(points),bool)
    if len(lines):z[sh.STRtree(lines).query(points,predicate='dwithin',distance=d)[0]]=True
    return z
def split(g):
    for p in sh.get_parts(g):
        if p.geom_type=='LineString' and p.length>1:yield p
        elif p.geom_type in ('MultiLineString','GeometryCollection'):yield from split(p)
def scan(b,tree,codes,root,cache):
    x,y=b;tile=sh.box(x,y,x+12000,y+12000)
    ii=np.sort(tree.query(tile));res=[]
    if not len(ii):return res
    seg,ix=sh.get_parts(sh.intersection(tree.geometries[ii],tile),return_index=True)
    keep=(sh.get_type_id(seg)==1)&(sh.length(seg)>28.)
    seg=seg[keep];names=codes[ii[ix[keep]]]
    if not len(seg):return res
    route,hard,water=load_blocks(root,x,y)
    m,ways=osm(cache,x,y)
    route=np.concatenate((route,ways[m[:,0]>=21]))
    # Sample at <=3 m and test against full lines (no vertex-only matching).
    lengths=sh.length(seg);n=np.ceil(lengths/3).astype(int)+1
    start=np.cumsum(n)-n;ids=np.repeat(np.arange(len(seg)),n)
    stations=(np.arange(len(ids))-start[ids])/(n[ids]-1)*lengths[ids]
    points=sh.line_interpolate_point(seg[ids],stations)
    near=hits(points,route,10.5)
    possible=np.flatnonzero(~near)
    if not len(possible):return res
    far=np.zeros(len(points),bool)
    far[possible]=~hits(points[possible],route,19.)
    invalid=np.zeros_like(far)
    invalid=hits(points,hard,4.)|hits(points,water,2.2)
    # Retain sustained non-matches. A legal route displaced a few metres
    # from the mapped tread is insufficient evidence for another trail.
    valid=~(near|invalid)
    hardtree=sh.STRtree(hard)
    for i in np.unique(ids[far&valid]):
        a=start[i];r=valid[a:a+n[i]]
        cut=np.flatnonzero(np.diff(np.r_[False,r,False]))
        for j,k in zip(cut[::2],cut[1::2]):
            lo,hi=a+j,a+k-1
            if stations[hi]-stations[lo]<36 or np.sum(far[lo:hi+1])<7:continue
            for direction in [-1,1]:
                pos=lo if direction==-1 else hi
                # Recover short approaches at each end, stopping at hard exclusions.
                for step in range(1,5):
                    ix=pos+step*direction
                    if ix<a or ix>=a+n[i] or invalid[ix]:break
                    if direction<0:lo=ix
                    else:hi=ix
            g=sh.simplify(substring(seg[i],stations[lo],stations[hi]),.59)
            if not g.is_simple or not g.is_valid or g.length<36:continue
            if len(hardtree.query(g,predicate="dwithin",distance=2.0)):continue
            res.append((names[i],g))
    return res
def main(a):
    grid=pages(a.priority); credits={}; source=[]
    for path in sorted(a.data.glob('??[1-4].json')):
        dataset=json.loads(path.read_text());fs=dataset['features']
        if not fs:continue
        credit=fs[0]['properties']['Attribution']
        if 'Open Government Licence' not in credit:raise ValueError(path)
        country=path.stem[:2];k=int(path.stem[2])
        credits[path.name]=[hashlib.sha256(path.read_bytes()).hexdigest(),credit]
        geo=sh.from_geojson([json.dumps(f['geometry']) for f in fs],on_invalid='ignore')
        geo=geo[~sh.is_missing(geo)]
        geo=sh.transform(geo,project.transform,interleaved=False)
        for g in geo:
            if g.is_empty:continue
            for z in split(g):
                if z.length>28:source.append((path.stem,z))
        print(path.stem,len(fs),flush=True)
    tree=sh.STRtree([z for _,z in source]);codes=np.array([k for k,_ in source])
    coords=[b for b in blocks(grid) if len(tree.query(sh.box(*b,b[0]+12000,b[1]+12000)))]
    print(len(coords),'blocks',flush=True)
    with ThreadPoolExecutor(max_workers=a.jobs) as pool:
        hits0=[]
        for n,row in enumerate(pool.map(partial(scan,tree=tree,codes=codes,root=a.layers,cache=a.cache),coords)):
            hits0.extend(row)
            if n%20==0:print(n,len(hits0),flush=True)
    print('raw',len(hits0),flush=True)
    # Clip to selected pages then suppress duplicated council geometry at
    # borders and dual-recorded byways. Keep the stronger designation.
    accepted=[];bucket=collections.defaultdict(list);counts=collections.Counter()
    for code,g in sorted(hits0,key=lambda v:(-int(v[0][2]),-v[1].length,v[0])):
        x,y,r,t=g.bounds;cells=[];prior=set();tiles=[]
        for i in range(max(0,int((x-244012)//600)),min(660,int((r-243988)//600)+1)):
            for j in range(max(0,int((y-79812)//600)),min(580,int((t-79788)//600)+1)):
                if not grid[j,i]:continue
                cells.append((i,j));prior.update(bucket[i,j])
                u,v=244000+i*600,79800+j*600
                tiles.append(sh.box(u,v,u+600,v+600))
        if not tiles:continue
        geom=sh.intersection(g,sh.union_all(tiles))
        if prior:
            neighbours=[accepted[i][1] for i in sorted(prior) if g.distance(accepted[i][1])<7.]
            if neighbours:geom=geom.difference(sh.union_all(sh.buffer(neighbours,6.,quad_segs=3)))
        for v in split(geom):
            if v.length<31:continue
            for cell in cells:bucket[cell].append(len(accepted))
            accepted.append((code,v));counts[code]+=v.length
    features=[]
    for code,g in accepted:
        kind=[0,21,22,22,23][int(code[-1])]
        feat=dict(kind=kind,style=3 if kind<23 else 4,width={21:.94,22:1.6,23:2.6}[kind],faint=True,source=code)
        features.append(dict(type='Feature',properties=feat,geometry=dict(type='LineString',coordinates=np.round(sh.get_coordinates(g),2).tolist())))
    a.output.write_text(json.dumps(dict(type='FeatureCollection',features=features),separators=(',',':')))
    a.output.with_suffix('.sources').write_text(json.dumps(credits,ensure_ascii=False,indent=1))
    print({k:round(v*.001,2) for k,v in sorted(counts.items())},flush=True)
    print('total',len(features),sum(counts.values()),flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    for key in ['data','priority','layers','cache','output']:p.add_argument(key,type=Path)
    p.add_argument('--jobs',type=int,default=4)
    main(p.parse_args())
