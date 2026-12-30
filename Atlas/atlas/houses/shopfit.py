"""Match mapped public premises to occupied solids in the simulator.

The OSM feature remains in the private evidence index. The simulator
retains an unsigned type, and an optional entrance sector and bay. A point
in open space never creates a building. An outline of a shop's grounds is
weaker evidence than the footprint itself. Prefer a single roof per source.
"""
from math import sin,cos
from collections import defaultdict,Counter
import numpy as np
import shapely as sh
from . import observed as fmt,shopindex
from .masses import ANNEX,LEFT,RIGHT

TYPES=('none','retail','pub','hotel','cafe','restaurant','bar','takeaway','bakery',
       'convenience','grocer','butcher','post_office','pharmacy','bank','salon','service','supermarket','kiosk')
assert set(TYPES[1:])==set(shopindex.KINDS)
# Positions refer to the two eaves then the two cross walls, counter-
# clockwise along the elevation as seen by an observer facing the wall.
def face(plan,x,y):
    e,n,angle,length,width,use,flags=plan[:7]
    u=(x-e)*cos(angle)+(y-n)*sin(angle)
    v=(y-n)*cos(angle)-(x-e)*sin(angle)
    side=0;at=0;gap=1.68
    if abs(u)<length*.5-.17 and abs(abs(v)-.5*width)<gap:
        gap=abs(abs(v)-.5*width)
        side=1 if v<0 else 2
        at=(u if v<0 else -u)/length
    if abs(v)<width*.5-.17 and abs(abs(u)-.5*length)<gap and not int(flags)&(RIGHT if u>0 else LEFT):
        side=4 if u>0 else 3
        at=(v if u>0 else -v)/width
    return (side,min(15,max(1,round(8+16*at))))if side else (0,0)

def choose(rows,a,rectangles,stat):
    active=np.flatnonzero(np.isin(a[:,5],[0,3,7])&((a[:,6].astype('u1')&ANNEX)==0)&
                          (a[:,3]>=3.48)&(a[:,4]>=4.10)&(a[:,3]<=39.8)&(a[:,4]<=24))
    if not len(active)or not rows:return {}
    g=rectangles(a[active])
    tree=sh.STRtree(g)
    geoms=np.array([v['geometry']for v in rows],dtype=object)
    obs=sh.area(geoms);area=sh.area(g)
    i,j=tree.query(geoms,predicate='intersects')
    if not len(i):return {}
    planar=obs[i]>.01
    overlap=np.zeros(len(i))
    overlap[planar]=sh.area(sh.intersection(geoms[i[planar]],g[j[planar]]))
    union=overlap/np.maximum(area[j]+obs[i]-overlap,1.e-5)
    choices=defaultdict(list)
    for k,(src,slot) in enumerate(zip(i,j)):
        row=rows[src];role=row['role'];item=row['attributes']
        target=int(active[slot]);p=a[target];L,W=p[3],p[4]
        large=L>24.8 or W>16.2
        # Resist turning a whole covered arcade or warehouse into one
        # apparent cafe based on a point-only marker inside it.
        if large and (role!='footprint' or row['kind']not in ('bank','hotel','supermarket','pub','retail')):continue
        if row['kind']=='kiosk'and (role!='footprint' or area[slot]>64):continue
        if role=='point':
            xy=row['geometry']
            margin=xy.distance(g[slot].boundary)
            if margin<.21 or area[slot]>372 or L>21 or W>15.98:continue
            if p[5]!=3 and area[slot]>248 and row['kind']not in ('hotel','pub','supermarket'):continue
            rank=.37+min(.235,margin*.063)+.063*(p[5]==3)
        else:
            fill=overlap[k]/area[slot];ratio=overlap[k]/obs[src]
            if role=='site':
                if fill<.73 or ratio<.51:continue
                rank=.445+.33*union[k]
            else:
                if fill<.55 or ratio<.28:continue
                rank=.75+.31*union[k]
            if g[slot].covers(sh.Point(row['anchor_e'],row['anchor_n'])):rank+=.067
        door=face(p,item['entrance_e'],item['entrance_n'])if 'entrance_e'in item else (0,0)
        if door[0]:rank+=.25
        choices[src].append((rank,target,door))
    fitted=defaultdict(list)
    for src,candidates in choices.items():
        candidates.sort(reverse=True)
        score,slot,door=candidates[0]
        if len(candidates)>1 and score-candidates[1][0]<.115:
            stat['ambiguous_target']+=1;continue
        fitted[slot].append((score,src,door))
    answer={}
    for slot,candidates in fitted.items():
        candidates.sort(reverse=True)
        score,src,door=candidates[0];row=rows[src]
        role=row['role'];kind=row['kind']
        similar=[rows[j]['kind']for q,j,_ in candidates if score-q<.12]
        if len(set(similar))>1:
            if set(similar)<={'convenience','grocer','post_office','retail'}:
                kind='post_office' if 'post_office'in similar else 'convenience'
            elif set(similar)<={'cafe','restaurant','takeaway','bakery'}:kind='cafe'
            elif set(similar)<={'pub','bar','restaurant','hotel'}:kind='pub'
            else:
                # More than one tenant can occupy a wider mixed-use plan.
                # In this case a generic shop glazing treatment is enough.
                kind='retail'
            stat['shared_premises']+=1
            door=(0,0)
        rgb=item=None
        if role=='footprint':
            item=row['attributes']
            if 'facade_colour'in item:rgb={'rgb':list(item['facade_colour'])}
            elif 'facade_colour_name'in item:rgb={'label':item['facade_colour_name']}
        answer[slot]=kind,door,role,rgb
        stat['shop_'+role]+=1;stat['street_'+kind]+=1
        stat['street_doors']+=bool(door[0])
    return answer
def attach(bounds,a,notes,stat,rectangles,surface):
    x,y,r,t=bounds
    rows=shopindex.read(x-22,y-22,r+22,t+22)if len(a)else []
    places=choose(rows,a,rectangles,stat)
    for slot,(kind,(side,u),role,tint)in places.items():
        values=list(notes.get(slot,(0,)*14))
        assert len(values)==14
        values[0]|=fmt.SHOP
        values[1]|=u<<4
        # An explicit existing building colour always takes precedence.
        if tint and not values[0]&fmt.WALL:
            rgb=surface({'status':'single','options':[tint]})
            if rgb is not None:
                values[0]|=fmt.WALL
                values[2:5]=list(rgb)
                stat['wall']+=1
        values[-1]=(side<<5)|TYPES.index(kind)
        notes[slot]=tuple(values)
    stat['streetfronts']=len(places)
    return places
