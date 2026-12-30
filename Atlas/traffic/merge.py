"""Merge degree-two OSM ways into journeys. Keep a single clock across scenery seams.
This is the same family of lines and minimum lengths as Open Sky Tools/Journeys.py.
The route data remain © OpenStreetMap contributors, ODbL 1.0.
"""
from pathlib import Path
import json,sys,time,struct
import numpy as np
import shapely as sh

HERE=Path(__file__).resolve().parent
ORIGIN=np.array([502000.,108000.])
MIN=[0,95,95,95,130,170,165,150,255,290,140,175,185,0,200,0,1800]

def boundary(extent):
    en=np.array(json.loads(extent.read_text()))
    shape=sh.union_all(sh.box(*en.T,*(en+12000).T))
    assert shape.geom_type=='Polygon' and not shape.interiors
    original=sh.union_all([sh.box(460000,91800,568000,132000),sh.box(460000,132000,488800,152400)])
    # Leave room for left-driving offsets and centreline smoothing, including at corners.
    region=sh.difference(shape.buffer(-6,join_style='mitre'),original.buffer(6,join_style='mitre'))
    sh.prepare(region)
    return region

def segments(src,name,kind,direction,region):
    n=np.fromfile(src/(name+'.counts'),dtype='<u4')
    xy=np.memmap(src/(name+'.xy'),dtype='<f8',mode='r').reshape(-1,2)
    offset=np.r_[0,np.cumsum(n,dtype=np.int64)]
    assert offset[-1]==len(xy)
    # Only partition the most numerous local street and path classes. Source
    # geometry stays whole. Every through road, cycleway and rail is global.
    groups=None
    if len(n)>200000:
        ij=(xy[offset[:-1]]//60000).astype('i4')
        groups=ij[:,0]+32*ij[:,1]
    for group in (np.unique(groups) if groups is not None else [None]):
        if group is None:
            g=sh.from_ragged_array(sh.GeometryType.LINESTRING,xy,(offset,))
        else:
            isel=np.flatnonzero(groups==group)
            arity=n[isel]
            off=np.r_[0,np.cumsum(arity,dtype=np.int64)]
            idx=np.arange(off[-1])+np.repeat(offset[isel]-off[:-1],arity.astype('i8'))
            g=sh.from_ragged_array(sh.GeometryType.LINESTRING,xy[idx],(off,))
        merged=sh.line_merge(sh.multilinestrings(g),directed=bool(direction))
        del g
        pieces=sh.get_parts(merged)
        del merged
        pieces=pieces[sh.length(pieces)>=MIN[kind]]
        if not len(pieces):continue
        # Select clipped components, retaining direction on one-way links.
        pieces=sh.simplify(pieces,.31 if kind<=8 else .39,preserve_topology=False)
        inside=sh.contains(region,pieces)
        partial=pieces[(~inside)&sh.intersects(region,pieces)]
        parts=[pieces[inside]]
        if len(partial):
            q=sh.get_parts(sh.intersection(partial,region))
            parts.append(q[sh.get_type_id(q)==1])
        lines=np.concatenate(parts)
        if not len(lines):continue
        lines=sh.remove_repeated_points(lines,tolerance=.25)
        lines=lines[sh.length(lines)>=MIN[kind]]
        if not len(lines):continue
        lines=sh.segmentize(lines,175.)
        # Sort by 2 km neighbourhood so nearby routes share virtual memory pages.
        p=sh.get_coordinates(sh.get_point(lines,0))
        order=np.lexsort((p[:,0],p[:,1],p[:,0]//2000,p[:,1]//2000))
        yield lines[order]

def main(extent,stage=HERE):
    src=stage/'lines'; out=stage/'merged';out.mkdir(parents=True,exist_ok=True)
    inventory=json.loads((src/'inventory.json').read_text());reg=boundary(extent)
    assert not inventory['no_indexed_extract']
    totals={}
    for name in sorted(inventory['ways']):
        target=out/(name+'.raw')
        kind,direction=map(int,name.split('_'))
        start=time.monotonic();count=vertices=0;km=0.
        with target.with_suffix('.part').open('wb') as f:
            for lines in segments(src,name,kind,direction,reg):
                _,xy,(offsets,)=sh.to_ragged_array(lines)
                counts=np.diff(offsets)
                assert counts.min()>=2
                p=(xy-ORIGIN).astype('<f4')
                assert np.isfinite(p).all()
                f.write(struct.pack('<4I',kind,direction,len(counts),len(p)))
                f.write(counts.astype('<u4').tobytes())
                f.write(p.tobytes())
                km+=float(sh.length(lines).sum()*.001);count+=len(lines);vertices+=len(p)
        target.with_suffix('.part').replace(target)
        totals[name]=[count,vertices,round(km,3)]
        print(name,count,vertices,round(km),round(time.monotonic()-start,1),flush=True)
    (out/'stats.json').write_text(json.dumps(totals,indent=2)+'\n')
    print('routes, points, km:',np.sum(list(totals.values()),axis=0),flush=True)
if __name__=='__main__':
    main(Path(sys.argv[1]) if len(sys.argv)>1 else HERE.parent/'extent.json',
         Path(sys.argv[2]).resolve() if len(sys.argv)>2 else HERE)
