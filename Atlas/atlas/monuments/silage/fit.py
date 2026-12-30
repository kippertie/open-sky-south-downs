"""Conservative farmyard placement. Work in metres in the National Grid.
Authoritative input footprints originate in the agricultural index. A
paired surface can supply a height, never an extra unrecorded structure.
"""
from ..model import *
from ..rail.structures import oriented
from ..sample import evaluate,water,route
from ...houses.holiday.coverage import block,candidates_at,rectangles
from ...terrain import full
from . import iter_candidates,iter_observations
from .candidates import _dimensions
from collections import Counter
from dataclasses import dataclass,asdict
from scipy.spatial import cKDTree
import random,json
STORE=SRC/'monuments/silage_sites'

@dataclass
class Site:
    x:float
    y:float
    a:float
    length:float
    width:float
    kind:str
    key:int
    height:float
    measured:bool
    use:int
    polygon:bool
    base:float=0
    low:float=0
    high:float=0
    grade:float=0
    suppress:tuple=()
    def rectangle(self):
        return rectangle(self.x,self.y,self.a,self.length,self.width)
    def shape(self):
        if self.kind=='silage_bunker':return self.rectangle()
        return sh.Point(self.x,self.y).buffer(.5*self.width,quad_segs=7)
def rectangle(x,y,a,l,w):
    p=oriented((x,y),a)
    return sh.Polygon([p(l*i,w*j)for i,j in ((-.5,-.5),(.5,-.5),(.5,.5),(-.5,.5))])
def qualify(row,o,c):
    key=int(row['candidate_id'][:8],16)
    rng=random.Random(key)
    k=row['category'];g=row['geometry']
    bunker=k=='silage_bunker'
    pt=g.geom_type=='Point'
    raw=row['height_m']
    if o['road_exclusion'] or o['wall_exclusion']:
        c['mapped_road_or_wall']+=1;return
    if pt:
        if bunker:c['clamp_without_plan']+=1;return
        x,y=g.coords[0];a=0.;l=w=2.976 if k=='grain_silo'else 2.179
    else:
        if not g.is_valid:g=sh.make_valid(g)
        if g.is_empty or g.area<2.85:c['negligible']+=1;return
        x,y,a,l,w=footprint(g)
        assert list(np.round([l,w],2))==_dimensions(g)or np.allclose((l,w),_dimensions(g),atol=.015)
    if block(x,y)not in full:c['outside']+=1;return
    if bunker:
        if l<7.2 or w<4.27 or l>90 or w>44 or g.area/(l*w)<.872:c['shape']+=1;return
        # Fit within the recorded plan. Where an angled retaining wall
        # truncates one corner, shorten the corresponding range in steps.
        l-=.34;w-=.33
        for i in range(7):
            if g.buffer(.093).covers(rectangle(x,y,a,l,w)):break
            l*=.972;w*=.972
        else:c['irregular']+=1;return
        if l<7.1 or w<4.08:c['small']+=1;return
    else:
        if not pt:
            if l/w>1.53 or w<1.73 or g.area/(l*w)<.68 or w>13:
                c['shape']+=1;return
            # The source may be a many-sided ring or a square. Keep a
            # little clearance for the raised seams of adjacent tanks.
            l=w=min(w*.958,2*sqrt(g.area/np.pi)*.976)
            if not g.buffer(.163).covers(sh.Point(x,y).buffer(.485*w,quad_segs=6)):
                c['irregular']+=1;return
    observed=o['peak_height_m']
    measured=False
    if bunker:
        # A low return over an open bay is not evidence of high fill.
        # Reject very high ranges more consistent with tree or shed roofs.
        if observed is not None and observed>7.25:
            c['tall_return']+=1;return
        h=raw if raw and 1.19<raw<5.23 else observed
        measured=h is not None and 1.09<h<5.6
        mid=o.get('surface_p50_m')
        use=int((mid or 0.)>.83) if o['reliability']=='strong' and mid is not None else int(rng.random()<.591)
        if not measured:h=rng.uniform(1.93,3.39)
        if not use:h=min(h,3.45)
        h=max(1.39,min(4.65,h))
    else:
        grain=k=='grain_silo'
        h=raw if raw and 1.5<raw<27 else observed
        if h is not None and h>max(15.,w*3.7):c['tall_return']+=1;return
        measured=h is not None and h>1.46
        if h is not None and h<=1.46 and o['reliability']=='strong':
            c['low_return']+=1;return
        if not measured:
            h=min(9.7,2.61+1.034*w)if grain else min(4.31,1.7+.4*w)
            h*=rng.uniform(.85,1.16)
        use=int(grain and h>5.68 and h>1.78*w and w<4.97)
    return Site(x,y,a,l,w,k,key,float(h),bool(measured),use,not pt)
def ground(data,c):
    # 5 x 3 sampling supports cross-slope rejection and a longitudinal
    # plane. Probe six extra points to orient a clamp's open end toward
    # the nearest hard standing. Keep trial and production identical.
    coords=[]
    for s in data:
        p=oriented((s.x,s.y),s.a)
        coords.extend(p(s.length*i,s.width*j)for i in (-.48,-.25,0,.25,.48)for j in(-.45,0,.45))
        coords.extend(p((s.length*.5+d)*sign,0)for sign in (-1,1)for d in (2.,5.,9.))
    q=evaluate(coords).reshape(-1,21)
    for s,raw in zip(data,q):
        inside=raw[:15]
        if min(inside['pitch'])<=0 or np.any(water(inside)):
            c['unsuitable_ground']+=1;continue
        a=inside['z'].reshape(5,3).astype(float)
        s.low=float(a.min());s.high=float(a.max())
        s.base=float(np.median(a))
        if s.kind=='silage_bunker':
            if np.max(np.ptp(a,axis=1))>1.57 or np.ptp(a)>3.8:
                c['steep']+=1;continue
            ramp=raw[15:]
            side=(route(ramp)>0).reshape(2,3).dot([3.,2.,1.])
            if side[1]>side[0]or(side[1]==side[0]and a[-1].mean()<a[0].mean()):
                s.a+=tau*.5;a=a[::-1,::-1]
            s.grade=float((a[-1].mean()-a[0].mean())/(s.length*.96))
            s.base=float(a.mean())
            plane=s.base+s.grade*s.length*np.array([-.48,-.25,0,.25,.48])[:,None]
            if np.max(abs(a-plane))>1.01 or abs(s.grade)>.085:
                c['sloping_floor']+=1;continue
        elif np.ptp(a)>min(1.91,.24*s.height+.18):
            c['steep']+=1;continue
        yield s
def footprints(rows,c):
    obs={o['candidate_id']:o for o in iter_observations()}
    data=[]
    for row in rows:
        c['catalogue']+=1
        s=qualify(row,obs[row['candidate_id']],c)
        if s:data.append(s)
    assert len(obs)==c['catalogue']
    # Preserve the better of two overlapping sites and keep individually
    # mapped tanks in arrays. Do not put a tank inside a bunker.
    data.sort(key=lambda s:(-s.polygon,-s.measured,-s.width,s.key))
    polys=np.array([s.shape() for s in data],object)
    idx=sh.STRtree(polys)
    keep=set()
    for i,p in enumerate(polys):
        for j in idx.query(p,predicate='intersects'):
            if j in keep and p.intersection(polys[j]).area>.068:
                c['multiple']+=1;break
        else:
            keep.add(i);yield data[i]
def farm_evidence(s):
    from ... import landuse
    x,y=s.x,s.y
    active={'farmyard','farmland','meadow','pasture'}
    source=landuse.read(x-5,y-5,x+5,y+5)
    labels={k for k,v in source.items() if np.any(sh.intersects_xy(v,x,y))}
    if not labels.isdisjoint(('industrial','storage','quarry','railway','commercial','retail','port')):
        return 'farmyard' in labels
    if active.intersection(labels):return True
    return any(min(sh.distance(sh.Point(x,y),v),default=10)<4.7
               for k,v in source.items() if k=='farmyard')

def choose(data,houses,c):
    cells=defaultdict(list)
    for s in data:
        s.suppress=()
        if s.kind=='silage_bunker' and not farm_evidence(s):
            # A bunker silo can also hold aggregates or road salt.
            # Model the retaining bay only if its cargo is ambiguous.
            s.use=0
            s.height=min(3.6,s.height)
            c['utility_bays']+=1
        cells[block(s.x,s.y)].append(s)
    for (x,y),items in sorted(cells.items()):
        polys=[s.shape()for s in items]
        centres=np.array([[s.x,s.y]for s in items])
        b=candidates_at(houses,x,y,polys)
        if not len(b):yield from items;continue
        span=np.hypot(b[:,3],b[:,4])*.51
        radius=max(hypot(s.length,s.width)*.52 for s in items)+1
        close=cKDTree(centres).query(b[:,:2],k=1)[0]<span+radius
        b=b[close]
        if not len(b):yield from items;continue
        boxes=rectangles(b)
        tree=sh.STRtree(boxes)
        for s,p in zip(items,polys):
            # A small replacement mask must never erase the neighbour.
            # Suppress only a co-located plan entirely representing this
            # bin, never a house, broad store or another part of the farm.
            clear=True
            for i in tree.query(p.buffer(.37),predicate='intersects'):
                com=boxes[i].intersection(p).area
                home=int(b[i,5])in (0,7)
                if not home and s.polygon and com>.59*boxes[i].area and p.covers(boxes[i].centroid):
                    # The existing plan centre, not the centre of the
                    # new building, controls suppression in the engine.
                    u,v=map(float,b[i,:2])
                    close_by=np.square(b[:,:2]-(u,v)).sum(axis=1)<1.28
                    if np.any(close_by & np.isin(b[:,5],(0,7))):
                        c['neighbour']+=1;clear=False;break
                    s.suppress+=((u,v),);continue
                if com>min(.219,.026*p.area)or (home and com>.035):
                    c['house_conflict'if home else 'shed_conflict']+=1;clear=False;break
            if clear:
                if s.suppress:c['replace']+=1
                yield s
def collect(final=False,sampled=False):
    f=STORE/'ground.json'
    if sampled and final:raise ValueError('Production requires fresh samples')
    if not sampled:
        c=Counter()
        data=list(ground(list(footprints(iter_candidates(),c)),c))
        f.write_text(json.dumps(dict(records=[asdict(s)for s in data],audit=dict(c))))
    else:
        d=json.loads(f.read_text());data=[Site(**r)for r in d['records']];c=Counter(d['audit'])
    print('Farm sites after ground checks',len(data),dict(c),flush=True)
    houses=ROOT/'pack/Houses' if final else SRC/'study/links21'
    out=list(choose(data,houses,c))
    for s in out:
        c[s.kind]+=1;c['measured']+=s.measured;c['point']+=not s.polygon
        if s.kind=='silage_bunker':c['filled']+=s.use
    if len({s.key for s in out})!=len(out):raise ValueError('Unexpected duplicate')
    print('Farm models',len(out),dict(c),flush=True)
    (STORE/('fits.json'if final else 'fits_trial.json')).write_text(json.dumps(dict(records=[asdict(s)for s in out],audit=dict(c))))
    return out,c
if __name__=='__main__':collect()
