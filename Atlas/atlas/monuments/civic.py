"""Build geolocated civic and religious silhouettes from the town catalogue.
Select mapped fabric over point fits. Use local heights for the main mass and
peaks where supported, then measured tags, then bounded type estimates. The
last are scenery approximations. The audit sidecar records the source class.
"""
import sys,argparse,json,os,time,traceback,collections
from pathlib import Path
from .fabric import *
from .land import block,District,height
from . import towers
from .parishes import profile as parish
from ..terrain import full
from ..towns.catalogue import get,descendants,iter_bbox
SACRED={'church','chapel','abbey','cathedral','minster','worship','temple','mosque','synagogue'}
TALL={'castle_keep','castle_gate','tower_house','castle','fort','stately_home','town_hall','historic_building','highrise','civic','observatory','watermill'}
BEACONS={'lighthouse','windmill','religious_tower','spire','tower','water_tower','observation_tower','clock_tower','gasometer','storage_tank','silo','chimney','obelisk','cooling_tower'}
PAIRED={'minster','abbey','cathedral'}
SIGNAL={'minster','cathedral','lighthouse','castle_keep','religious_tower','clock_tower','spire','windmill','cooling_tower'}
def clip(x,a,b):return min(max(x,a),b)
def local(s):
    return frozenset(k for k in s if k is not None)
def in_home(x,y):
    return 501950<=x<=526050 and 107950<=y<=117050
def keep(f,low,high,traffic):
    if f.alias_of or f.kind not in SACRED|TALL|BEACONS:return False
    if f.prior_placements and f.kind not in SACRED:return False
    if block(f.easting,f.northing) not in full:return False
    if not (64500 < f.easting < 711500 and -3700 < f.northing < 1015300):return False
    if in_home(f.easting,f.northing):return False
    if f.condition in ('demolished','construction','proposed','abandoned','ruined','ruin','derelict'):return False
    if f.tags.get('building')in('ruins','construction','demolished')or f.tags.get('ruins')=='yes':return False
    if f.attached and f.role=='component' and f.kind not in ('castle_keep','clock_tower'):return False
    if f.kind=='lighthouse':
        if 428000<=f.easting<=431000 and 84000<f.northing<86100:return False
        return True
    if f.uid in towers.MILLS:return True
    if f.footprint is None:return False
    if f.footprint.area<9 or f.footprint.area>34000:return False
    if f.kind in BEACONS:
        if f.kind in ('chimney','tower','obelisk','water_tower','storage_tank','silo','gasometer') and low<.35 and high<.62:return False
        if f.kind in ('tower','obelisk','chimney') and f.tags.get('tower:type')in('communication','lighting','electricity','radar'):return False
        return True
    if f.kind in SACRED and (f.uid in parish.DATA or low>.31 or high>.53 or f.kind in PAIRED):return f.footprint.area>35
    if f.kind in TALL:
        return (low>=.53 or high>.67 or (f.kind in ('castle','highrise','castle_keep')and high>.4)) and f.footprint.area>=40
    return False
def worth(f,low,high):
    if f.uid in parish.DATA:return 27.
    if f.uid in towers.LIGHTS or f.uid in towers.MILLS:return 24.
    return 7*(f.kind in SIGNAL)+5*(f.kind in ('stately_home','castle'))+3*(f.kind in SACRED)+2*(f.footprint_source=='osm')+min(f.footprint.area*.00012,2.) if f.footprint else .1
def scale(t,obs,dims,ground):
    tags=t.mapped_dimensions
    height_tag=tags.get('height_m')or tags.get('levels',0)*3.15
    sacred=t.kind in SACRED
    if obs and (obs['median_m']<2.2 or obs['median_m']>255 or obs['ground_span_m']>35 or (obs['supported_top_m']>84 and obs['quality']!='clear' and not height_tag)):
        obs=None
    x,y,a,l,w=dims
    base=obs['bare_ground_m'] if obs and abs(obs['bare_ground_m']-ground)<5.7 else ground
    if obs:
        g=obs['p25_m'];n=obs['median_m'];peak=obs['supported_top_m']
        if sacred:
            e=clip(.86*g,3.1,34.)
            h=clip(.55*n+.35*min(obs['p90_m'],1.7*n)+min(w*.07,2.5),e+.75,1.58*e+5.1)
            h=max(e+.55,min(h,peak+.07))
        else:
            h=clip(max(n,.66*n+.34*obs['p90_m']),3.,224.)
            e=clip(.91*g,h-min(5,.42*h),h-.64)
            if h>=23. and h-e<3.2:e=h
        src='measured'
    else:
        levels=tags.get('levels')
        peak=height_tag if height_tag else (min(38.,max(5.,.56*w+.06*l)) if sacred else 5.6+min(l*.091,8.8))
        h=clip(peak,3.1,195.)
        e=h-min(5.2,w*.245,.39*h)
        src='mapped' if height_tag else 'estimated'
    shape=t.tags.get('roof:shape','')
    if shape=='flat' or t.kind=='highrise':
        h=clip(height_tag or h,4.,270.)
        e=h
    elif 'roof_height_m'in tags and tags['roof_height_m']<h*.62:e=h-tags['roof_height_m']
    elif 'eaves_m'in tags and tags['eaves_m']<=h:e=tags['eaves_m']
    return base,max(2.1,e),max(2.1,h),max(h,peak),src,obs
def summit(t,poly,dims,base,eave,roof,obs,peak):
    # Only use a measured tower when a summit is supported by neighbours in
    # the footprint. A tree overhanging the east end is not a spire.
    x,y,a,l,w=dims
    if obs:
        points=[p for p in obs['peaks'] if p['confidence']>=.59 and p['prominence_m']>=3.25 and
                p['height_m']>roof+2.1 and p['outside_hot_cells']<=2 and p['height_m']<=175]
    else:points=[]
    if t.uid=='w138164896':
        return [(396041.6,82042.5,a,7.3,7.55,18.87,False)]
    ret=[]
    for k in points:
        loc=sh.Point(k['east'],k['north'])
        if not poly.buffer(.52).covers(loc):continue
        width=clip(k['diameter_m']*1.21,3.45,min(17.,max(4.8,w*.58)))
        # Pull the tower inwards from roof points near the footprint edge.
        inset=poly.buffer(-width*.32,quad_segs=1)
        if not inset.is_empty and not inset.covers(loc):
            from shapely.ops import nearest_points
            q=nearest_points(loc,inset)[1]
            if q.distance(loc)>width*.48:continue
            loc=q
        if any(hypot(p[0]-loc.x,p[1]-loc.y)<p[3]+width*.58 for p in ret):continue
        top=k['height_m']
        spire=(top>max(24.,roof*1.68)and (top-roof)>width*1.8)or t.tags.get('roof:shape')=='pyramidal'
        ret.append((loc.x,loc.y,a,width,width,top,spire))
        if len(ret)>=(4 if t.kind in PAIRED else 1):break
    return ret
def chapel(m,t,p,measure,low,high,built=False):
    poly=sh.orient_polygons(p)
    dims=footprint(poly)
    cx,cy,a,l,w=dims
    ground=height(cx,cy)
    base,e,h,peak,how,obs=scale(t,measure,dims,ground)
    stone,roof,tile,rooftile=colours(t)
    sacred=t.kind in SACRED
    rich=(low>.54 or high>.71 or t.kind in SIGNAL or t.uid=='w138164896')
    major=t.kind in ('cathedral','minster','castle_keep')or t.uid=='w138164896'
    lod=FAR if (major and l>19) or h>44 and high>.62 else LOCAL
    q=sh.get_coordinates(poly)
    foot=min(base,ground,*[height(*pt)for pt in q[::1+len(q)//17]])-1.15
    foot=max(base-40.,foot)
    if w<2.2 or l<3.5 or w>255 or l>305 or (not sacred and l/w>14):return None
    if t.kind in ('castle_keep','castle_gate','tower_house') and poly.area/(l*w)>.79 and min(l,w)>5.:
        tower(m,(cx,cy),a,l,w,foot,base+h,stone,tile,lod=lod,rich=False)
        return how
    if t.uid in parish.DATA and sacred and poly.area>max(24,t.footprint.area*.54):
        parish.detail(m,t,poly,dims,parish.DATA[t.uid],obs,summit(t,poly,dims,base,e,h,obs,peak),
                      (stone,roof,tile,rooftile),foot,base,e,h,peak)
        return 'parish'
    if t.kind=='highrise':roof=PALE;rooftile=ZINC
    assembly(m,poly,base,foot,base+e,base+h,(cx,cy),a,w,(stone,roof,tile,rooftile),lod,sacred,rich,True)
    if sacred and not built:
        found=summit(t,poly,dims,base,e,h,obs,peak)
        for x,y,b,r,s,ht,spire in found:
            if not 6<=ht<=177:continue
            body=clip(ht*.55,h+1.2,ht-2.) if spire else ht
            lev=FAR if major or (ht>30. and low>.69) else LOCAL
            tower(m,(x,y),b,r,s,foot,base+ht,stone,tile,body=base+body,lod=lev,rich=rich,spire=spire)
        if not found and t.kind in ('minster','cathedral')and l>40 and not obs:
            r=min(w*.43,16.)
            if poly.contains(sh.Point(cx,cy)):
                tower(m,(cx,cy),a,r,r,foot,base+max(h+5,h*1.59),stone,tile,lod=FAR,rich=rich)
    if t.kind in ('stately_home','historic_building','town_hall','watermill') and h-e>.8 and l>11 and w>6 and rich:
        for sign in (-.28,.28):
            c=(cx+sign*l*cos(a),cy+sign*l*sin(a))
            if poly.contains(sh.Point(c)):
                low_box(m,quad(c,a,1.16,.68),base+e,base+h+1.08,tone(stone,.86),stone,tile,FLINT,LOCAL)
                for shift in (-.33,.33):
                    pos=(c[0]+shift*cos(a),c[1]+shift*sin(a))
                    frustum(m,pos,.14,base+h+1.,base+h+1.49,.15,(153,86,62),DARK,CLAY,CLOSE,7)
    return how
def beacon(m,t,measure,low,high):
    light=towers.LIGHTS.get(t.uid)
    mill=towers.MILLS.get(t.uid)
    poly=t.footprint
    if poly is not None:
        p=max(polygons(poly),key=lambda a:a.area,default=None)
        if p is None:return
        x,y,a,l,w=footprint(p)
        if (l<1 or l>168 or w>141) and not light:return
        if l/max(1,w)>2.3 and not light and t.kind not in ('clock_tower','water_tower'):return
    elif t.kind=='lighthouse' or mill:
        x,y=t.easting,t.northing
        a,l,w=(0.,7.,7.) if mill else (0.,5.2,5.2)
    else:return
    k=t.kind
    # Only regular isolated round tanks warrant replacing a roof.
    if k in ('gasometer','storage_tank','silo','cooling_tower')and (l/w>1.24 or w<5.):return
    dim=t.mapped_dimensions
    floor=height(x,y);r=clip(.25*(l+w),.8,68.)
    # Do not use nearby building heights from a loosely matched beacon.
    if light:
        if l>18. or l/max(w,1.)>1.75:
            x,y=t.easting,t.northing
            floor=height(x,y);measure=None;r=3.55
        if light[1]:r=light[1]
    if measure and abs(measure['bare_ground_m']-floor)<4.:floor=measure['bare_ground_m']
    obs=measure and measure['supported_top_m']
    value=dim.get('height_m')or obs or 3.1*dim.get('levels',0)
    if light and light[0]:value=light[0]
    if mill and mill[0]:value=mill[0]
    if k=='cooling_tower' and value and value<25. and r>18.:return
    if not value and k in ('tower','clock_tower','chimney','obelisk','observation_tower'):return
    if k=='lighthouse'and not value and r>7:return
    h=clip(value or {'lighthouse':15.,'cooling_tower':100.,'silo':12.,'religious_tower':17.,'windmill':11.6}.get(k,8.),3.,310.)
    if k=='lighthouse' and (h<4.6 or h>83):return
    if h<4.5 and w<8:return
    if k in ('chimney','spire')and h<10:return
    top=floor+h
    rich=low>.65 or high>.68
    lod=FAR if (k in ('lighthouse','windmill') or h>51.)else LOCAL
    if k in ('religious_tower','spire','clock_tower') or (k=='tower' and t.circularity and t.circularity<.85):
        spire=k=='spire' or t.tags.get('roof:shape')in ('pyramidal','cone')or h>4.8*w
        tower(m,(x,y),a,l,w,floor-1.2,top,body=floor+h*.59 if spire else top,lod=lod,spire=spire,rich=rich)
    else:
        if not towers.render(m,t,(x,y),a,r,floor,h,lod):return
    if (light and light[0]) or (mill and mill[0]):return 'reference'
    return 'mapped' if dim.get('height_m') else 'measured' if obs else 'mapped' if value else 'estimated'
def gather(d,box):
    candidates=[]
    for t in iter_bbox(d.db,box,include_settlements=False):
        x,y=t.easting,t.northing
        if not(box[0]<=x<box[2] and box[1]<=y<box[3]):continue
        val,h,traffic=d.interest(x,y)
        if keep(t,val,h,traffic):candidates.append((t,val,h))
    candidates.sort(key=lambda i:(-worth(*i),i[0].uid))
    return candidates
class Occupied:
    """Small square buckets for overlap and point/footprint matching."""
    def __init__(self):self.buckets=collections.defaultdict(list)
    def cells(self,p):
        l,b,r,t=p.bounds
        for j in range(int(b//64),int(t//64)+1):
            for i in range(int(l//64),int(r//64)+1):yield i,j
    def conflict(self,p):
        for i in self.cells(p):
            for q in self.buckets.get(i,()):
                if p.intersects(q)and p.intersection(q).area>.45*min(p.area,q.area):return True
        return False
    def add(self,p):
        for i in self.cells(p):self.buckets[i].append(p)
def add_area(m,d,box,verbose=False,exclusions=(),record=None,include=None,occupied=None):
    counts=collections.Counter()
    candidates=gather(d,box);seen=occupied or Occupied()
    for t,low,high in candidates:
        if t.uid in exclusions or (include and not include(t)):continue
        covered=t.footprint
        if covered is None:covered=sh.Point(t.easting,t.northing).buffer(3.1,quad_segs=2)
        if not covered.is_valid:covered=sh.make_valid(covered)
        if covered.area<.1 or covered.bounds[2]-covered.bounds[0]>500 or covered.bounds[3]-covered.bounds[1]>500:continue
        if seen.conflict(covered):continue
        prior=set(d.neighbours(covered))
        if prior and (t.kind not in SACRED or prior-{'spire','belfry'} or covered.area<68.):continue
        if t.prior_placements and not prior:continue
        obs=d.measure(t)
        done=None
        initial=m.tris.copy()
        try:
            if t.kind in BEACONS:
                done=beacon(m,t,obs,low,high)
            else:
                for part in polygons(covered):
                    if part.area<24:continue
                    for p in polygons(part.simplify(.27 if low>.6 else .46,preserve_topology=True)):
                        r=chapel(m,t,p,obs,low,high,bool(prior))
                        if r:done=r
        except Exception as e:
            raise RuntimeError((t.uid,t.kind,t.name,t.easting,t.northing)) from e
        if done:
            counts[t.kind]+=1;counts['@'+done]+=1
            if prior:counts['+body']+=1
            seen.add(covered)
            if record is not None:record.append([t.uid,t.kind,round(t.easting,2),round(t.northing,2),done,*(a-b for a,b in zip(m.tris,initial))])
            if verbose:print(t.uid,t.kind,t.name,done)
    return counts
if __name__=='__main__':
    from .castle import castle,Profile
    m=Model();d=District()
    castle(m,d.db,Profile())
    print(add_area(m,d,(395400,81500,396500,82500),True))
    m.save(ROOT/'stage/Monuments')
