"""Build a spatially indexed road, railway and trail centreline survey.
Pass AtlasRoutes.py survey folder, output folder. Preserve OSM travel direction
on one-way links and join matching endpoints only. No people or vehicle data.
"""
import collections,math,pickle,sys,struct,zlib
from pathlib import Path
import numpy as np, shapely as sh
root,out=map(Path,sys.argv[1:3])
domain=sh.Polygon([(-41994,-15994),(65994,-15994),(65994,23994),(-13206,23994),(-13206,44394),(-41994,44394)])
sh.prepare(domain)
classes=collections.defaultdict(list)
for path in sorted(root.glob('*.routes')):
    ways=pickle.load(open(path,'rb'))[0]
    for t,flags,points in ways:
        if flags&2 or t==15:continue
        # Separate motor, pedestrian, public horse-access and cycle traffic.
        kind=[0,1,2,3,4,5,6,7,8,9,10,11,12,12,14,0,16,2,3,4][t]
        if t in (9,10,12,13,14):
            if not flags&16 and (t==14 or flags&8):kind=14
            elif flags&32:kind=11
            elif t==14:kind=12
        if not kind:continue
        oneway=bool(flags&1) if t<=8 or t>=16 else False
        classes[(kind,oneway)].append(points)
    del ways
counts=collections.Counter();km=collections.Counter();bins=collections.defaultdict(set);routes=[]
base=np.array([502000,108000])
# More strictly prune service spurs than artery and path sections.
minimum=[0,95,95,95,130,170,165,150,255,290,140,175,185,0,200,0,1550]
for (kind,oneway),ways in sorted(classes.items()):
    # Merge straight through degree-two nodes. Highways sharing the exact
    # endpoint can join, crossings on different levels cannot.
    geom=sh.linestrings(np.concatenate(ways).astype(float)-base,indices=np.repeat(np.arange(len(ways)),[len(w) for w in ways]))
    routes0=sh.line_merge(sh.multilinestrings(geom),directed=oneway)
    parts=sh.get_parts(routes0)
    parts=parts[sh.length(parts)>=minimum[kind]]
    for road in parts:
        if not sh.intersects(domain,road):continue
        if not sh.contains(domain,road):
            pieces=sh.get_parts(sh.intersection(road,domain))
        else:pieces=[road]
        for line in pieces:
            if line.length<minimum[kind]:continue
            if kind==16 and line.length<1800:continue
            line=line.simplify(.33 if kind<9 else .49,preserve_topology=False)
            # Subdivide very long motorway stretches for robust broad phase.
            pts=sh.get_coordinates(sh.segmentize(line,180.))
            if not 2<=len(pts)<65536:continue
            ds=np.hypot(*np.diff(pts,axis=0).T)
            pts=pts[np.r_[True,ds>.19]]
            if len(pts)<2:continue
            length=np.sum(np.hypot(*np.diff(pts,axis=0).T))
            signature=zlib.crc32(pts.astype('<f4').tobytes())
            # Suppress duplicate lanes already flown by the original local
            # schedules. Keep new road classes, riders and extra path parties.
            old=np.all((pts[:,0]>=0)&(pts[:,0]<=24000)&(pts[:,1]>=0)&(pts[:,1]<=9000))
            if old and kind in (3,4,5,16):continue
            # Treat a few mapped tracks as cyclists when access is tagged.
            ident=len(routes)
            routes.append(struct.pack('<BBHIf',kind,int(oneway),len(pts),signature,length)+pts.astype('<f4').tobytes())
            counts[kind]+=1;km[kind]+=length*.001
            for x,y in set(map(tuple,np.floor(pts/2000).astype(int))):
                bins[(x,y)].add(ident)
print('Regions',len(bins),'paths',len(routes),'kilometres',round(sum(km.values())))
for k,n in sorted(counts.items()):print(k,n,round(km[k],1))
with open(out/'Journeys.bin','wb') as f:
    f.write(struct.pack('<8sI',b'SDMOVE01',len(routes)))
    f.writelines(routes)
    print(f.tell(),'bytes')
