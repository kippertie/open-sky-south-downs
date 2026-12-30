"""Align platforms, station canopies and signal boxes with the active railway.
The physical outlines, topology and infrastructure tags come from the private
OSM index. Keep tracks used as geometric constraints out of the exported mesh.
"""
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
import time,math,zlib
import numpy as np
import shapely as sh
from shapely.ops import substring
from . import RailIndex
from ..model import polygons,footprint,lens,frame,between
from .. import sample
MODES={None,'rail','light_rail','narrow_gauge','preserved'}
FEATURES=('platform','canopy','shelter','signal_box','turntable','station_building')
# Check a range of routes, including branch lines and heritage stations.
PILOTS=[(472337,139689),(462954,132402),(458856,132445),(466893,135334),
        (396211,82066),(402909,78918),(445741,119020),(376568,478937),
        (530420,115555),(447743,129989),(474346,123548),(521820,105295),
        (459564,451670),(330545,213682),(463684,152536),(321430,342192),
        (594972,149142),(345586,293575),(315028,342897),(289564,812313)]
def pilot(x,y):
    return any(abs(x-a)<880 and abs(y-b)<880 for a,b in PILOTS)
def on_ground(f):
    return f.mode in MODES and not f.attributes['bridge'] and f.surface and f.dimensions.get('layer',0)>=0
def line_segments(g):
    if g.geom_type=='LineString':
        yield g
    elif hasattr(g,'geoms'):
        for p in g.geoms:yield from line_segments(p)

class Alignment:
    """Route geometry local to a platform. Prefer a mapped outline when
    both a platform centreline and a polygon describe the same space."""
    def __init__(self,lines):
        self.paths=np.array([f.geometry for f in lines],dtype=object)
        self.tags=lines
        self.index=sh.STRtree(self.paths)
    def closest(self,g,d):
        return self.index.query(g,predicate='dwithin',distance=d)
    def edges(self,shape):
        nearest=self.closest(shape,19.)
        if not len(nearest):return None,False,False
        # Retain historical and narrow-gauge evidence in the immediate
        # station only. A parallel main line may have different use.
        local=self.paths[nearest]
        shortest=sh.distance(local,shape)
        near=nearest[shortest<max(8.,shortest.min()+1.25)]
        historic=any(self.tags[k].heritage for k in near)
        small=any(self.tags[k].mode=='narrow_gauge' for k in near)
        return sh.union_all(local),historic,small

def line_platform(f,routes,small):
    """Extend a mapped edge away from the line, or centre a wider one.
    The track buffer below removes any overlap on the running side.
    """
    radius=1.02 if small else 1.68
    for g in line_segments(f.geometry):
        if g.length<7 or g.length>900:continue
        g=sh.simplify(g,.21)
        z=g.interpolate(.5,normalized=True)
        dist=routes.distance(z)
        if dist>10.:continue
        width=min(8.,max(1.7,f.dimensions.get('width_m',3.45 if not small else 2.8)))
        if f.tags.get('railway')=='platform_edge' or dist<radius+1.38:
            a,b=g.interpolate(.42,normalized=True),g.interpolate(.58,normalized=True)
            if a.distance(b)<.15:continue
            line=sh.shortest_line(z,routes)
            x,y=list(line.coords)[-1]
            cross=(b.x-a.x)*(y-z.y)-(b.y-a.y)*(x-z.x)
            q=sh.buffer(g,width*(-1. if cross>0 else 1.),single_sided=True,cap_style='flat',join_style='bevel')
        else:
            q=sh.buffer(g,width/2,cap_style='flat',join_style='bevel')
        yield q

def raised_parts(f,lines,covers):
    g=f.geometry
    routes,historic,small=lines.edges(g)
    if routes is None:return
    # A point-only platform has no trustworthy bearing or extent.
    if g.area<.01:
        if g.length<7:return
        outlines=covers.query(g,predicate='dwithin',distance=1.25)
        if len(outlines):
            seen=sh.union_all(covers.geometries[outlines])
            if sh.intersection(g,sh.buffer(seen,1.37)).length>.54*g.length:return
        sources=line_platform(f,routes,small)
    else:sources=polygons(g)
    clearance=.98 if small else 1.548
    forbidden=sh.buffer(routes,clearance,quad_segs=3,cap_style='round')
    for outer in sources:
        if outer.area<9 or outer.area>23500:continue
        q=sh.simplify(outer,.163)
        if sh.intersects(q,forbidden):q=sh.difference(q,forbidden)
        for v in polygons(q):
            if v.area<9 or v.length<13 or v.length>2500:continue
            if v.area*2/v.length<.73:continue
            if sh.distance(routes,v)>8.:continue
            geom=sh.orient_polygons(sh.segmentize(sh.simplify(v,.08),6.6))
            xy=sh.get_coordinates(geom)
            if not 5<=len(xy)<=1700:continue
            # Project exterior and interior vertices separately onto the
            # matching centreline. A curved or island platform can be several
            # hundred metres long and cannot use one constant elevation.
            points=sh.points(xy)
            w=sh.shortest_line(points,routes)
            foot=sh.get_coordinates(sh.get_point(w,-1))
            if len(foot)!=len(xy):continue
            separation=np.linalg.norm(foot-xy,axis=1)
            yield Deck(f,geom,xy,foot,separation,historic or f.heritage,small)

@dataclass
class Deck:
    feature:object
    poly:object
    xy:np.ndarray
    foot:np.ndarray
    distance:np.ndarray
    heritage:bool
    narrow:bool
    def samples(self):
        return np.vstack([self.xy,self.foot])
    def register(self,r):
        a,b=np.split(r,2)
        if np.any(a['pitch']<=0) or np.any(b['pitch']<=0):return 'no land'
        if sample.deck(b).mean()>.22 or (sample.shore(a)<-1.).mean()>.08:return 'deck or water'
        track=b['z'].astype('f8')
        ground=a['z'].astype('f8')
        # A measured ground model may partly include the raised surface
        # or buildings. Retain clearance above the platform and any slope.
        gap=ground-track
        if np.median(np.abs(gap))>2.15 or np.percentile(abs(gap),90)>5:return 'steep'
        clearance=.64 if self.narrow else .936
        z=np.maximum(ground+.142,track+clearance)
        z=np.minimum(z,ground+1.87)
        # Suppress a large rise measured on a station wall or railway side.
        self.z=z
        self.ground=ground
        self.xyz={tuple(p):float(h)for p,h in zip(self.xy,z)}
        return 'valid'

@dataclass
class Roof:
    feature:object
    poly:object
    track:object
    heritage:bool
    def samples(self):
        x,y,r,l,w=footprint(self.poly)
        self.shape=x,y,r,l,w
        self.xy=sh.get_coordinates(sh.segmentize(self.poly,10.))
        return np.vstack([self.xy,[x,y]])
    def register(self,r):
        if np.any(r['pitch']<=0):return 'no land'
        if np.mean(sample.shore(r)<-.25)>.15:return 'water'
        if np.ptp(r['z'])>12:return 'steep'
        self.z=r['z'][:-1].astype('f8')
        self.floor=float(r['z'][-1])
        self.lo=float(r['z'].min())
        self.hi=float(r['z'].max())
        return 'valid'

def roofs(f,lines,covers):
    """Do not create a station or canopy at a name-only marker."""
    routes,historic,small=lines.edges(f.geometry)
    if routes is None:return
    for p in polygons(f.geometry):
        if not (3.<p.area<14500 and p.length<1500):continue
        if f.kind in ('canopy','shelter') and not len(covers.query(p,predicate='dwithin',distance=2.3)):continue
        if f.kind=='turntable' and not 20<p.area<1050:continue
        if f.kind=='signal_box'and (p.area>=170 or sh.distance(p,routes)<.46):continue
        p=sh.orient_polygons(sh.simplify(p,.14))
        if p.area<3. or min(footprint(p)[3:])<.92:continue
        yield Roof(f,p,routes,historic or f.heritage)

def collect(final=False):
    t=time.monotonic()
    rect=(65300,0,690000,999500)
    def wanted(f):
        if not on_ground(f):return False
        x,y=f.geometry.centroid.coords[0]
        return final or pilot(x,y)
    def subset(r,types):
        if final:
            return [f for f in r.query(rect,kinds=types,states='active',surface_only=True,exact=False)if wanted(f)]
        data={}
        for e,n in PILOTS:
            for f in r.query((e-1080,n-1080,e+1080,n+1080),kinds=types,states='active',surface_only=True):
                if on_ground(f)and ('track'in types or wanted(f)):data[f.uid]=f
        return [data[k]for k in sorted(data)]
    with RailIndex()as r:
        track=Alignment(subset(r,('track',)))
        items=subset(r,FEATURES)
    decks0=[f.geometry for f in items if f.kind=='platform' and f.geometry.area>4.]
    index=sh.STRtree(decks0)
    plan=[];stats=Counter();lens0=[]
    for f in items:
        if f.kind=='platform':gen=raised_parts(f,track,index)
        else:gen=roofs(f,track,index)
        for item in gen:
            plan.append(item)
            stats[f.kind]+=1
            lens0.append(item.samples())
    print('Layout',len(items),len(track.paths),stats,len(plan),'time',round(time.monotonic()-t,1),flush=True)
    q=sample.evaluate(np.concatenate(lens0))
    k=0;stats.clear();valid=[]
    for item,array in zip(plan,lens0):
        reason=item.register(q[k:k+len(array)])
        k+=len(array)
        if reason=='valid':valid.append(item)
        stats[reason]+=1
    assert k==len(q)
    if final and stats['no land']>0:
        # The map is for Great Britain and the Isle of Wight. The rail
        # evidence index also contains offshore islands and coastal points.
        print('Missing land check',stats['no land'],flush=True)
    print('Registration',stats,'seconds',round(time.monotonic()-t,1),flush=True)
    return valid,stats,track

