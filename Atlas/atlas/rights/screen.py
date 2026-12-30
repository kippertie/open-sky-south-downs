"""Create national ROW segments absent from compiled roads and path lines.

Uses existing Atlas 12 km compiled layer blocks, never downloads or derives
new map data. A route is eligible only where a run of at least 36 m lies more
than 10.5 m from the mapped network; short gaps are dropped to avoid parallel
traces caused by small alignment differences.
"""
from __future__ import annotations
import argparse, json, sqlite3, struct, zlib
from pathlib import Path
import numpy as np
import shapely as sh
from shapely.ops import substring


def mapped_lines(root, e, n):
    found=[]; barriers=[]
    for path in root.glob(f'*/{e}_{n}.z'):
        if path.parent.name.endswith('.new') or not path.parent.name.startswith(('osm_','os_')): continue
        with path.open('rb') as f:
            while size:=f.read(4):
                raw=zlib.decompress(f.read(struct.unpack('<I',size)[0])); p=0
                while p<len(raw):
                    ident,k,flags,width,length=struct.unpack_from('<qBBfI',raw,p); p+=18
                    if ((k<=22 and k>=1) or k in (25,74,76,77)):
                        try:
                            geom=sh.from_wkb(raw[p:p+length])
                            if k in (25,74):
                                if not geom.is_empty: barriers.append(geom)
                            elif geom.geom_type=='LineString' and geom.length>1: found.append(geom)
                            elif geom.geom_type=='MultiLineString': found.extend(g for g in sh.get_parts(geom) if g.length>1)
                        except Exception: pass
                    p+=length
    return found, barriers


def eligible_gaps(line, tree, barriers):
    length=line.length
    n=max(2,int(np.ceil(length/3))+1)
    stations=np.linspace(0.,length,n)
    points=sh.line_interpolate_point(line,stations)
    near=np.zeros(n,bool)
    if tree is not None:
        idx=tree.query(points,predicate='dwithin',distance=10.5)[0]
        near[idx]=True
    invalid=np.zeros(n,bool)
    if barriers is not None:
        bad=barriers.query(points,predicate='dwithin',distance=2.2)[0]
        invalid[bad]=True
    good=~(near|invalid)
    cuts=np.flatnonzero(np.diff(np.r_[False,good,False]))
    for a,b in zip(cuts[::2],cuts[1::2]):
        if b-a<7 or stations[b-1]-stations[a]<36: continue
        lo=max(0.,stations[a]-3); hi=min(length,stations[b-1]+3)
        part=substring(line,lo,hi)
        if part.length>=36: yield part


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--database',type=Path,default=Path(__file__).resolve().parents[2]/'cache'/'rights'/'routes.sqlite')
    ap.add_argument('--layers',type=Path,default=Path(__file__).resolve().parents[2]/'layers')
    a=ap.parse_args()
    manifest_path=a.database.parent/'screen_manifest.json'
    manifest_path.unlink(missing_ok=True)
    con=sqlite3.connect(a.database)
    legacy_path=Path(__file__).resolve().parents[2]/'lowlevel'/'rights'/'ways.geojson'
    legacy_obj=json.loads(legacy_path.read_text()) if legacy_path.is_file() else {'features':[]}
    legacy=[]
    for feature in legacy_obj.get('features',[]):
        try:
            geom=sh.from_geojson(json.dumps(feature.get('geometry')),on_invalid='ignore')
            legacy.extend(g for g in sh.get_parts(geom) if g.geom_type=='LineString' and g.length>1)
        except Exception: pass
    legacy_tree=sh.STRtree(legacy) if legacy else None
    print(f'Existing ROW supplement lines loaded: {len(legacy):,}',flush=True)
    con.executescript('DROP TABLE IF EXISTS gaps; DROP TABLE IF EXISTS gap_bounds; CREATE TABLE gaps(id INTEGER PRIMARY KEY, authority TEXT, designation INTEGER, wkb BLOB, length REAL); CREATE VIRTUAL TABLE gap_bounds USING rtree(id,minx,maxx,miny,maxy);')
    blocks=con.execute('SELECT min(minx),max(maxx),min(miny),max(maxy) FROM route_bounds').fetchone()
    if blocks[0] is None: raise SystemExit('source route database is empty')
    minx,maxx,miny,maxy=blocks
    # Compiled Atlas blocks use the 244000,79800 local origin from the
    # existing map pack, not a zero-aligned grid.
    ex0=max(100000,244000+((int(minx)-244000)//12000)*12000)
    ex1=min(700000,244000+((int(maxx)-244000)//12000)*12000)
    ny0=max(0,79800+((int(miny)-79800)//12000)*12000)
    ny1=min(700000,79800+((int(maxy)-79800)//12000)*12000)
    outid=0; seen=set(); total=0.; count=0
    for e in range(ex0,ex1+1,12000):
      for n in range(ny0,ny1+1,12000):
        ids=[row[0] for row in con.execute('SELECT id FROM route_bounds WHERE maxx>=? AND minx<=? AND maxy>=? AND miny<=?',(e,e+12000,n,n+12000))]
        if not ids: continue
        base, water=mapped_lines(a.layers,e,n)
        if legacy_tree is not None:
            base.extend(legacy_tree.geometries[legacy_tree.query(sh.box(e,n,e+12000,n+12000))])
        mapped=sh.STRtree(base) if base else None
        exclusions=sh.STRtree(water) if water else None
        clip=sh.box(e,n,e+12000,n+12000)
        candidates=con.execute('SELECT authority,designation,wkb FROM routes WHERE id IN ('+','.join('?' for _ in ids)+')',ids).fetchall()
        for authority,des,wkb in candidates:
            line=sh.from_wkb(wkb)
            cut=sh.intersection(line,clip)
            if cut.is_empty: continue
            lines=[g for g in sh.get_parts(cut) if g.geom_type=='LineString' and g.length>=36]
            for part in lines:
              for gap in eligible_gaps(part,mapped,exclusions):
                coords=sh.get_coordinates(gap.normalize())
                key=(des,np.rint(coords).astype('<i4',copy=False).tobytes())
                if key in seen: continue
                seen.add(key); outid+=1; total+=gap.length
                x,y,r,t=gap.bounds
                con.execute('INSERT INTO gaps VALUES(?,?,?,?,?)',(outid,authority,des,gap.wkb,gap.length))
                con.execute('INSERT INTO gap_bounds VALUES(?,?,?,?,?)',(outid,x,r,y,t));count+=1
        con.commit()
        if (e-ex0)//12000 % 20==0 and n==ny0: print(f'easting {e}: {count:,} gap segments, {total/1000:.1f} km',flush=True)
    con.execute('CREATE INDEX gap_source ON gaps(authority,designation)'); con.commit()
    con.execute('VACUUM')
    con.close()
    result={'segments':count,'length_km':round(total/1000,1),'minimum_unmatched_length_m':36,
      'mapped_network_distance_m':10.5,'sample_spacing_max_m':3,'water_exclusion_distance_m':2.2,
      'cache_layers':str(a.layers),'existing_rights_file':str(legacy_path)}
    manifest_path.write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result))
if __name__=='__main__':main()
