"""Build deterministic swimmer territories in verified British fresh water."""

from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass, replace
from functools import lru_cache
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import time

import numpy as np
import shapely as sh

from bake import GRID_COLS, GRID_PITCH, GRID_ROWS, GRID_SOUTH, GRID_WEST, HIT, RESOURCES
from prepare_fleet import read_routes
from routes import (LIMIT, ORIGIN, Sea, cached_structures, hash32, make_legacy, nav_region,
                    parts, select_features, wet_polygon)
from atlas.monuments.maritime.water import FORESHORE, TIDAL, Water as OSWater, sheets
from survey import CHECK, ROOT

MAGIC = b'OSPOOL01'
RECORD = struct.Struct('<7fI4B')
GROUP_RADIUS = 5.3
SWAN, MALLARD, GREYLAG = range(3)
NAMES = ('mute swan', 'mallard', 'greylag goose')
PARK_WATERS = ('virginia water','serpentine','round pond','regent','hampstead','runnymede','abbotsbury',
               'henley','wroxham broad','radipole lake','broomhead reservoir','rutland water',
               'loch lomond','windermere','arthur','loch leven','strathclyde loch','llyn tegid','bala lake')


@dataclass
class Pool:
    e: float
    n: float
    a: float
    b: float
    bearing: float
    period: float
    key: int
    species: int
    adults: int
    young: int
    label: str
    source: str
    zone: tuple[int,int]
    clearance: float
    z: float = 0.


def variate(key):
    key &= 0xffffffff
    key = ((key ^ (key >> 16)) * 0x7feb352d) & 0xffffffff
    key = ((key ^ (key >> 15)) * 0x846ca68b) & 0xffffffff
    return (key ^ (key >> 16)) / 4294967296.


def fresh(item):
    label = item.name.strip().casefold()
    tags = item.tags
    kind = tags.get('water','')
    if not wet_polygon(item) or kind in ('river','canal','dock','basin','harbour','salt','lagoon','fish_pass'):
        return False
    if tags.get('waterway') in ('riverbank','dock','canal') or any(term in label for term in (
            'sewage','settlement lagoon','cooling pond','slurry','treatment works','settling pond',
            'wastewater','quench','tailings','docks','roath basin','swimming pool','model boating pool',
            'flood storage','abstracting','sludge','tide pool')):
        return False
    return bool(label or kind in ('lake','pond','reservoir','loch'))


def shape_particles(base, bank, key):
    core = base.buffer(-bank,quad_segs=5)
    for body in parts(core,'Polygon'):
        if body.area<90.:
            continue
        centre = body.representative_point()
        yield centre
        ring = sh.LineString(body.exterior.coords)
        total = ring.length
        trials = max(8,min(32,int(total/76.)))
        q = (np.arange(trials)+variate(key+1881))/trials * total
        yield from sh.line_interpolate_point(ring,q)


def pass_index(features, route_path, cameras):
    blockers = []
    for route in read_routes(route_path,cameras):
        scope = 28.+route.beam*.5+(8. if route.kind>=4 else 0.)
        blockers.append(sh.LineString(route.xy).buffer(scope,quad_segs=4))
    for label in ('ferry','fairway','canal','river','blocked_water','barrier','marina'):
        for f in features[label]:
            if label=='river' and nav_region(f) is None:
                continue
            margin = {'ferry':31.,'fairway':27.,'canal':17.,'river':18.,'barrier':12.,'marina':14.,
                      'blocked_water':11.}[label]
            blockers.append(sh.buffer(f.g,margin,quad_segs=4))
    return sh.STRtree(blockers)


class Freshness(OSWater):
    # A survey visits large named waters first. Retain the open source
    # tidal and foreshore indexes as it moves between BNG sheets.
    _sheet = lru_cache(maxsize=132)(OSWater._sheet.__wrapped__)

    def inland(self, envelope):
        for label in sheets(envelope.bounds):
            for family in (TIDAL, FORESHORE):
                _,tree = self._sheet(label,family)
                if len(tree.query(envelope,predicate='dwithin',distance=2.)):
                    return False
        return True


def zone_at(e,n):
    return (int(math.floor((e-64000.)/12000.)),int(math.floor((n+4200.)/12000.)))


def social_plan(key,n,area):
    a=variate(key+67);b=variate(key+756)
    lowland_chance=.30 if n<580000. else .24 if n<790000. else .10
    if n>960000.:lowland_chance=.04
    # Greylags favour broader waters. Resident and naturalised populations
    # occur in many regions, with a greater share in suitable Scottish lochs.
    goose_chance=.19 if n<610000. else .33
    if area<55000.:goose_chance*=.33
    if a<lowland_chance:
        adults=2
        young=2+int(variate(key+967)*3) if b<.47 else 0
        return SWAN,adults,young
    if a<lowland_chance+goose_chance:
        return GREYLAG,3+int(b*3),0
    return MALLARD,2+int(b*4),0


def stage(args):
    features,_=select_features(args.raw)
    print(f'Indexed {len(features["water"]):,} mapped water bodies.',flush=True)
    fresh_os=Freshness(args.vector)
    sea=Sea(args.resources/'Britain'/'Cover.bin')
    charts=pass_index(features,args.routes,json.loads(args.cameras.read_text()))
    structures=make_legacy(args.resources)+cached_structures(args.vector.parent/'monuments'/'maritime')
    for category,margin in (('restricted_axis',10.),('restricted_area',5.)):
        structures.extend(sh.buffer(f.g,margin,quad_segs=4) for f in features[category])
    buildings=sh.STRtree(structures)
    possible=[]
    for f in features['water']:
        if not fresh(f):continue
        for j,g in enumerate(parts(f.g,'Polygon')):
            if 11000.<g.area<160e6:
                seed=hash32(f'pool:{f.uid}:{j}')
                preferred=any(word in f.name.casefold() for word in PARK_WATERS)
                rank=math.log(g.area)*.46+variate(seed+439)*1.9+(.97 if f.name else 0.)+(8.8 if preferred else 0.)
                possible.append((rank,seed,f,g,preferred))
    possible.sort(key=lambda p:(-p[0],p[1]))
    counts=Counter(); close=defaultdict(list); completed=[]
    biggest=defaultdict(list)
    for step,(_,seed,item,base,preferred) in enumerate(possible):
        if step and step%3500==0:
            print(f'Checked {step:,}/{len(possible):,} waters; {len(completed):,} clear territories.',flush=True)
        rep=base.representative_point()
        rough_zone=zone_at(rep.x,rep.y)
        if counts[rough_zone]>=4 and not preferred:continue
        area=float(base.area)
        max_pools=3 if area>8e6 else 2 if area>1.7e6 else 1
        bank=26. if area>68000. else 19.
        points=list(shape_particles(base,bank,seed))
        if not points:continue
        boundary=base.boundary
        points=sorted(points,key=lambda p:abs(p.distance(boundary)-min(52.,26.+math.sqrt(area)*.032)))
        for p in points:
            if len(biggest[item.uid])>=max_pools:break
            e,n=p.x,p.y
            zone=zone_at(e,n)
            if counts[zone]>=4 or not LIMIT.contains(p):continue
            # Skip ocean cells and contaminated sites. A lake smaller than an
            # OS pixel can still pass the higher resolution render probe.
            if sea.wet(np.array([[e,n]])).item():continue
            west,north=int(e//1000),int(n//1000)
            if any((ex-e)**2+(ny-n)**2<267.**2 for i in range(west-1,west+2)
                   for j in range(north-1,north+2) for ex,ny in close[(i,j)]):continue
            if any(p.distance(q)<580. for q in biggest[item.uid]):continue
            key=hash32(f'{seed}:{round(e,1)}:{round(n,1)}')
            a=6.1+7.9*variate(key+917)
            b=2.7+.27*a+1.4*variate(key+697)
            if area<38000.:a*=.79;b*=.79
            envelope=p.buffer(a+GROUP_RADIUS,quad_segs=16)
            bank_clear=p.distance(boundary)-a-GROUP_RADIUS
            if bank_clear<7.9 or not base.covers(envelope):continue
            if len(charts.query(envelope,predicate='intersects')):continue
            if len(buildings.query(envelope,predicate='intersects')) or not fresh_os.inland(envelope):continue
            role,adult,young=social_plan(key,n,area)
            # Size and speed vary by flock. Peak movement stays under about
            # 0.8 m/s. The anchor never moves to a different water body.
            period=max(88.,2*math.pi*a/(.25+.25*variate(key+663)))
            turn=math.tau*variate(key+11)
            counts[zone]+=1
            close[(west,north)].append((e,n));biggest[item.uid].append(p)
            completed.append(Pool(e,n,a,b,turn,period,key,role,adult,young,item.name or 'Mapped freshwater',
                                  item.uid,zone,bank_clear))
    return completed


def measure(p):
    # Verify a disk that covers all swimming poses, flock offsets and ripples.
    angle=np.linspace(0.,math.tau,24,endpoint=False)
    rim=np.column_stack((np.cos(angle),np.sin(angle)))
    return np.array([[p.e,p.n],*([p.e,p.n]+rim*(p.a+GROUP_RADIUS)),
                     *([p.e,p.n]+rim[::2]*(p.a+GROUP_RADIUS)*.57)])


def height_checked(candidates,args):
    start=time.monotonic()
    source=args.output/'pool-terrain.xy'; result=args.output/'pool-terrain.hits'
    points=np.concatenate([measure(pool) for pool in candidates])
    points.astype('<f8').tofile(source)
    subprocess.run([args.probe,args.resources,source,result],check=True)
    raw=np.fromfile(result,dtype=HIT).reshape(len(candidates),37)
    require=(raw['pitch']>0)&((raw['bits']&255)<128)&(((raw['bits']>>29)&3)!=2)&((raw['bits']>>31)==0)
    require&=((raw['bits']>>8)&255)<19
    stable=[]
    discarded=Counter()
    for p, data, ok in zip(candidates,raw,require):
        if not ok.all():
            discarded['mapped water missing in streamed detail']+=1
            continue
        surface=np.maximum(data['z'],data['coarse'])
        if np.ptp(surface)>.34 or not np.all(np.isfinite(surface)) or not -.25<float(surface[0])<505.:
            discarded['non-level water']+=1
            continue
        z=float(data['z'][0])
        if p.species==SWAN and (z>186. or (p.n>900000. and z>95.)):
            p=replace(p,species=MALLARD,adults=3+int(2*variate(p.key+927)),young=0)
        stable.append(replace(p,z=z))
    print(f'Rendered water accepted {len(stable):,}/{len(candidates):,} flocks in {time.monotonic()-start:.1f}s.',flush=True)
    return stable,discarded


def grid(p):
    i=int((p.e-ORIGIN[0]-GRID_WEST)//GRID_PITCH)
    j=int((p.n-ORIGIN[1]-GRID_SOUTH)//GRID_PITCH)
    assert 0<=i<GRID_COLS and 0<=j<GRID_ROWS
    return i+GRID_COLS*j


def pack(path, pools):
    ordered=sorted(pools,key=lambda p:(grid(p),p.key))
    index=np.bincount([grid(p) for p in ordered],minlength=GRID_COLS*GRID_ROWS)
    index=np.r_[0,np.cumsum(index)].astype('<u4')
    with path.with_suffix('.part').open('wb') as f:
        f.write(struct.pack('<8sII',MAGIC,len(pools),0))
        index.tofile(f)
        for s in ordered:
            f.write(RECORD.pack(s.e-ORIGIN[0],s.n-ORIGIN[1],s.z,s.a,s.b,s.bearing,s.period,s.key,
                               s.species,s.adults,s.young,0))
    path.with_suffix('.part').replace(path)
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--routes',type=Path,default=ROOT.parent/'assets'/'Activity'/'WaterRoutes.bin')
    parser.add_argument('--cameras',type=Path,default=CHECK/'cameras.json')
    parser.add_argument('--raw',type=Path,default=CHECK/'raw')
    parser.add_argument('--vector',type=Path,default=ROOT/'cache'/'vector')
    parser.add_argument('--resources',type=Path,default=RESOURCES)
    parser.add_argument('--probe',type=Path,default=CHECK/'terrain-samples')
    parser.add_argument('--output',type=Path,default=CHECK/'new')
    args=parser.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    staged=stage(args)
    print(f'Mapped {len(staged):,} quiet freshwater swimming territories.',flush=True)
    pools,rejected=height_checked(staged,args)
    assert len(pools)>150 and len({p.key for p in pools})==len(pools)
    swans=[p for p in pools if p.species==SWAN]
    assert {p.young for p in swans}=={0,2,3,4}
    assert .30<sum(bool(p.young) for p in swans)/len(swans)<.65
    sha=pack(args.output/'PoolBirds.bin',pools)
    species=Counter(NAMES[p.species] for p in pools)
    report={'flocks':len(pools),'species':dict(species),'cygnet_families':sum(p.young>0 for p in pools),
            'blocks':len({p.zone for p in pools}),'data_sha256':sha,'rejected':dict(rejected),
            'sites':[dict(p.__dict__,species=NAMES[p.species]) for p in pools]}
    (args.output/'pool-report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({key:report[key] for key in ('flocks','species','cygnet_families','blocks','data_sha256','rejected')},indent=2))


if __name__=='__main__':
    main()
