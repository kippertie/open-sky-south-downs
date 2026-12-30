"""Site small public landmarks, preserving mapped identity and checking
the actual in-game roads, tidal mask, slope and built cover.

A raw point on the edge of a six-metre road can snap to the carriageway
in the simulator's two metre road grid. Only then allow a small lateral
adjustment into the same island. No arbitrary substitute site is used.
"""
from . import read
from .historic import OBJECTS
from .. import sample
from ..model import *
from ..land import block
from ...terrain import full
import json,zlib
from collections import Counter,defaultdict
OUT=SRC/'monuments/greens_models'
# Main silhouette, steps, plan, shaft, approximate height and orientation.
# Ground heights always come from the currently installed terrain.
SPECIAL={
'n1601778753':('corfe',4,4,8,4.32,6),
'n1334630469':('lantern',3,4,8,5.38,19),
'n3422433120':('east',2,4,8,4.18,-17),
'n5709766520':('gabled',2,4,8,5.32,31),
'w207871863':('coping',3,4,4,4.55,-19),
'n3669880961':('pillar_cross',1,4,4,3.88,26),
'w32397540':('latin',4,8,8,4.2,-7),
'n3306047717':('latin',3,6,4,4.35,21),
'n5739977445':('burford',1,4,8,4.95,-14),
}
SIMPLE={'obelisk','celtic_cross','cross','stone_cross','cairn','stele','standing_stone','stone','column','pillar','cenotaph'}
PREFIX=('market_cross','wayside_cross','war_memorial','monument','bandstand','lychgate','village_pump','stocks','maypole','fountain')
def clip(x,a,b):return min(max(x,a),b)
def chosen():
    records=read(64200,-4000,711800,1015400,PREFIX)
    accepted=[]
    ignore=set()
    for p in (SRC/'monuments').glob('*/exclude.json'):
        if p.parent!=OUT:ignore.update(json.loads(p.read_bytes()))
    grave=None
    for f in records:
        uid=f['uid'];a=f['attributes'];k=f['kind'];c=f['town_kind']
        if uid in ignore or f['area_peer_basis']=='same_kind_contains':continue
        if c not in (None,'monument','building','historic_building'):continue
        if c in ('building','historic_building')and k not in ('bandstand','lychgate'):continue
        if a.get('access') in ('no','private'):continue
        pos=f['anchor_e'],f['anchor_n']
        # Centre of the small triangular paved island. The OSM node is on
        # its north-west edge in the coarse road paint.
        if uid=='n1601778753':pos=(396027.06,82081.48)
        if uid=='n3422433120':pos=(468026.8,122131.28)
        if block(*pos) not in full:continue
        area=f['area_m2']or 0.;l=f['length_m']or 0.;w=f['width_m']or 0.
        tag=a.get('tagged_dimensions_m',{})
        height=tag.get('height',0)
        if height>22:continue
        shape=next(iter(a.get('form',[])),None)
        if k=='monument' and uid not in SPECIAL and shape not in SIMPLE:continue
        if k=='war_memorial' and shape and shape not in SIMPLE:continue
        # Mapped drinking fountains and long decorative pools need separate models.
        if k=='fountain' and (not 2.7<area<128 or w<1.6 or w*1.4<l or shape):continue
        if k=='bandstand' and area and (not 11<area<372 or w*1.84<l):continue
        if k=='lychgate' and (l>9 or area>47):continue
        if uid not in SPECIAL and k not in ('lychgate','bandstand','fountain')and (l>10 or area>44 or (w>0 and w*4<l)):continue
        if area and k in ('bandstand','lychgate','fountain'):
            x,y,r,L,W=footprint(f['geometry'])
            if f['geometry'].contains(sh.Point(x,y)):pos=x,y
        # A mapped gateway is normally asymmetric about the churchyard.
        # Find the wall tangent for gates mapped as points.
        axis=f['axis_deg']
        if k=='lychgate' and axis is None:
            if grave is None:
                lines=[r['geometry'].boundary for r in read(64200,-4000,711800,1015400,('cemetery','churchyard')) if r['role']=='area']
                grave=sh.STRtree(lines)
            q=sh.Point(*pos)
            ij=grave.query(q,predicate='dwithin',distance=6.)
            if len(ij):
                g=min([g for i in ij for g in sh.get_parts(lines[i])],key=q.distance)
                t=g.project(q);p=g.interpolate(max(t-1.4,0));s=g.interpolate(t+1.4)
                axis=atan2(s.y-p.y,s.x-p.x)*360/tau
        if axis is None:axis=-(a.get('direction_grid_deg')or 0)
        if uid in SPECIAL:axis=SPECIAL[uid][-1]
        accepted.append(dict(uid=uid,kind=k,shape=shape,position=pos,area=round(area,2),l=l,w=w,
                             seed=zlib.crc32(uid.encode()),axis=axis*tau/360,ht=height,
                             material=next(iter(a.get('material',[])),''),cap=next(iter(a.get('roof_material',[])),'')))
    accepted.sort(key=lambda t:(t['uid']not in SPECIAL,not t['area'],not t['shape'],t['uid']))
    return accepted
def anchors(tag):
    sites=chosen()
    OUT.mkdir(exist_ok=True,parents=True)
    # One batched page query includes a larger ring for the clearances of
    # wide pavilions, and a small central grid around narrow traffic islands.
    offsets=np.array([(i*.5,j*.5)for i in range(-4,5)for j in range(-4,5)if i*i+j*j<=16])
    radius=np.sqrt(np.sum(offsets**2,axis=1))
    check=np.array([(cos(k*tau/8),sin(k*tau/8))for k in range(8)])
    grid=np.array([s['position']for s in sites])[:,None,:]
    r=np.array([clip(s['w']*.42,1.25,7.5)for s in sites])
    delta=np.concatenate([np.broadcast_to(offsets,(len(sites),len(offsets),2)),check[None,:,:]*r[:,None,None]],axis=1)
    coords=grid+delta
    q,p=sample.evaluate(coords.reshape(-1,2),plot=True)
    q=q.reshape(coords.shape[:2]);p=p.reshape(q.shape)
    route=sample.route(q);land=sample.shore(q);deck=sample.deck(q)
    valid=(q['pitch']>0)&(land>0)&~deck
    house=p['roof']>32
    heavy=(route>=103)
    cost=4*radius[None,:]+heavy[:,:len(offsets)]*120+(~valid[:,:len(offsets)])*180
    score=cost+house[:,:len(offsets)]*36
    stats=Counter();result=[]
    bucket=defaultdict(list)
    for n,s in enumerate(sites):
        k=s['kind'];uid=s['uid'];special=uid in SPECIAL
        wide=k in ('bandstand','lychgate','fountain')
        j=int(np.argmin(radius if wide or s['area']>0 or uid in ('n3306047717','n3422433120') else score[n]))
        reason=''
        pt=coords[n,j];z=float(q[n,j]['z'])
        reach=1.5 if k in ('market_cross','war_memorial')or special else .8
        around=np.linalg.norm(delta[n]-delta[n,j],axis=1)<=reach
        if wide:around[-8:]=True
        good=valid[n]&around
        if not valid[n,j]:reason='not dry'
        # At Midhurst the central reserve is bordered by two parallel
        # mapped carriageways whose 2 m antialiasing halos meet. Retain
        # the original point, 5.9 m clear of either mapped centreline.
        elif uid not in ('n3306047717','n3422433120')and (heavy[n,j]or (not special and heavy[n,around].mean()>.46)):reason='transport'
        elif not wide and house[n,j]and not special:reason='building'
        elif np.max(np.abs(q[n,good]['z']-z))>(1.05 if wide or special else .69):reason='steep'
        elif wide and (not np.all(valid[n,-8:]) or np.any(heavy[n,-8:])):reason='wide edge'
        a,b=pt
        cell=(int(a//8),int(b//8))
        near=[v for i in range(-1,2)for j2 in range(-1,2)for v in bucket[cell[0]+i,cell[1]+j2]]
        if not reason and any(lens(v['pt'],pt)<(3.7 if v['kind']==k else 2.35)for v in near):reason='duplicate'
        if uid in OBJECTS:print(uid,k,reason or 'ok',pt.round(2),round(z,2),'move',round(radius[j],2),'road',route[n,j],'roof',p[n,j]['roof'])
        if reason:
            stats[reason]+=1;continue
        s.update(pt=[float(a),float(b)],z=round(z,3),low=round(float(q[n,good]['z'].min()),3),
                 delta=round(float(radius[j]),2),route=int(route[n,j]),pitch=float(q[n,j]['pitch']))
        result.append(s);bucket[cell].append(s)
    print('Checked',len(sites),'accepted',len(result),Counter(s['kind']for s in result),'omitted',stats)
    (OUT/(tag+'.json')).write_text(json.dumps(result,separators=(',',':')))
    return result
if __name__=='__main__':
    import sys
    anchors(sys.argv[1] if len(sys.argv)>1 else 'study')
