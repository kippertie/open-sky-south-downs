"""Match mapped boating features to the simulator's own wet and dry edges.

The OS water check in the source index and the ground mesh test here are
independent. A valid position on the map can fall on an unresolved bank,
a bridge or an unflattened cell in the finished model. Reject it there.
"""
from . import connect,candidates,features
from .domain import line_parts
from ..model import ROOT,SRC,cos,sin,hypot,Path,np,sh
from .. import sample
from collections import Counter
from contextlib import closing
import argparse,os
STUDY=SRC/'monuments/maritime'
DOMAIN=(64070,-4129,711930,1015730)

from .seaside import PUBLIC,EXCLUDE

def records():
    with closing(connect())as db:
        vessels=list(candidates(db,DOMAIN))
        works=[r for r in features(db,DOMAIN,kinds=('pier','jetty','pontoon'))
             if (r['uid']in PUBLIC or ((r['status']=='mapped' or (r['status']=='restricted'
                and r['kind']=='pier'and (r['geometry_length_m'] or 0)>55))and (r['wet_fraction']or 0)>.115))
                and not r['legacy_scene']and r['geometry_role'] in ('axis','area') and r['uid']not in EXCLUDE]
        # Many long, branched pontoon groups carry the generic pier tag.
        # The area-to-perimeter ratio reveals a narrow finger even when
        # the entire comb spans hundreds of metres. Respect fixed decks.
        marinas={r[0]for r in db.execute("SELECT id FROM feature WHERE kind in ('marina','mooring_area','small_craft_facility')")}
        for r in works:
            g=r['geometry']
            arm=2*g.area/max(g.length,.1)if r['geometry_role']=='area'else r['mapped_width_m']or 2.
            r['berth_arm']=(r['context_id']in marinas and r['uid']not in PUBLIC and r['floating']is not False
                and arm<4.9 and r['material']not in ('stone','masonry'))
    from .dense import extras
    vessels.extend(extras(DOMAIN))
    return vessels,works

def positions(r):
    g=r['geometry']
    if 'heading_rad'in r:
        a=np.array(g.exterior.coords)[:-1,:2];p=np.array([r['easting'],r['northing']])
        return np.vstack([p,p+.935*(a-p)])
    if r['geometry_role']=='axis':
        shapes=list(line_parts(g))
        if not shapes:return np.array([g.representative_point().coords[0][:2]])
        pts=[]
        for s in shapes:
            n=max(3,min(180,round(s.length/7.7)+1))
            pts.append(sh.get_coordinates(sh.line_interpolate_point(s,np.linspace(0.,1.,n),normalized=True)))
        return np.vstack(pts)
    # Sample through the area instead of using a bounding rectangle
    # whose centre often misses the head of an L-shaped pier entirely.
    centre=g.representative_point()
    pts=[np.array(centre.coords)]
    for p in sh.get_parts(g):
        if not hasattr(p,'exterior'):continue
        s=p.exterior
        n=max(4,min(240,round(s.length/8.4)))
        ring=sh.get_coordinates(sh.line_interpolate_point(s,np.arange(n)/n,normalized=True))
        pts.append(ring)
        if p.area>90.:
            x,y,u,v=p.bounds
            k=max(5.1,((u-x)*(v-y)/800.)**.5)
            mesh=np.mgrid[x+k*.5:u:k,y+k*.5:v:k].reshape(2,-1).T
            if len(mesh):pts.append(mesh[sh.contains_xy(p,*mesh.T)])
    return np.vstack(pts)
def measure(tests,filename):
    pts=[positions(r) for r in tests]
    idx=np.cumsum([0]+list(map(len,pts)))
    coords=np.vstack(pts)
    value=sample.evaluate(coords)
    print('Samples',len(coords),'loaded',np.count_nonzero(value['pitch']),'of',len(tests),'features',flush=True)
    with filename.with_suffix('.partial').open('wb')as f:
        np.savez_compressed(f,keys=np.array([r['uid']for r in tests]),idx=idx,pts=coords,value=value)
    filename.with_suffix('.partial').replace(filename)
def read(filename,objects):
    with np.load(filename)as f:
        coords=f['pts'];v=f['value'];keys=f['keys'];idx=f['idx']
    assert list(keys)==[r['uid']for r in objects] and len(v)==idx[-1]
    for i,r in enumerate(objects):
        a,b=idx[i:i+2]
        r['nodes']=coords[a:b];r['terrain']=v[a:b]
    return v

def checkboat(r):
    v=r['terrain']
    if min(v['pitch'])<=0:return 'outside'
    if sample.deck(v).any() or np.any(sample.route(v)>26):return 'route'
    if max(sample.shore(v))>-.25:return 'shore'
    if np.any(sample.water(v)==2):return 'mud'
    z=v['z'];u=v['coarse']
    # Clip the draft below the lowest hull station. Keep open water on
    # all sides in BOTH terrain LODs. The same rule covers freshwater.
    if max(z.max(),u.max())-min(z.min(),u.min())>.495:return 'slope'
    if max(np.abs(u-z))>.315:return 'step'
    r['z']=float(.69*np.median(z)+.31*np.median(u))
    if max(z)>r['z']+.29 or min(z)<r['z']-.315:return 'change'
    return 'ready'

def checkwork(r):
    v=r['terrain']
    if min(v['pitch'])<=0:return 'outside'
    if r['uid']in PUBLIC:
        # An exposed beach at low water can be dry for the full length
        # of a real pier. Use its footprint and the measured sand levels.
        h=min(.76,float(np.quantile(v['z'],.15)))
        r.update(z=max(-4.5,h),tidal=True,afloat=False)
        return 'ready'
    if np.mean(sample.deck(v))>.41:return 'crossing'
    w=(sample.shore(v)<-.25)&(sample.water(v)!=2)&~sample.deck(v)
    if not w.any() or np.mean(w)<.115:return 'dry'
    if r['geometry_role']=='axis' and np.mean(w)<.26:return 'shore'
    z=v['z'][w];tide=float(np.mean(sample.water(v)[w]==1))>.42
    floating=bool(r['floating'])or r['kind']=='pontoon'or r.get('berth_arm',False)
    h=float(np.median(z))
    dz=np.quantile(z,[.1,.9])
    if not tide and dz[1]-dz[0]>(.985 if floating else 2.14):return 'slope'
    if tide and abs(h-.76)<.12:h=.76
    if not (-5<=h<650):return 'height'
    r.update(z=h,tidal=tide,afloat=floating)
    return 'ready'
def ready(rebuild=False,final=False):
    groups=records();items=groups[0]+groups[1]
    file=STUDY/('harbours-pack.npz'if final else 'harbours-stage.npz')
    if rebuild or not file.is_file():measure(items,file)
    values=read(file,items)
    usable=[]
    for name,seq,check in zip(('boats','structures'),groups,(checkboat,checkwork)):
        stat=Counter();done=[]
        for r in seq:
            status=check(r);stat[status]+=1
            if status=='ready':done.append(r)
        print(name,stat,flush=True)
        usable.append(done)
    if final and np.count_nonzero(values['pitch']==0)>len(values)*.015:
        raise RuntimeError('Unexpected number of terrain gaps in full scenery')
    return usable

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--final',action='store_true');p.add_argument('--read',action='store_true')
    cfg=p.parse_args()
    boats,works=ready(not cfg.read,cfg.final)
    from .validate import WINDOWS
    for name,(l,b,r,t) in WINDOWS.items():
        def total(seq):return sum(l<q['easting']<r and b<q['northing']<t for q in seq)
        print(name,total(boats),total(works))

