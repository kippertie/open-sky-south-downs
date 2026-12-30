"""Mapped crossing barriers, buffer stops and signal posts.
These are static scenery objects only, with no operational indications.
"""
import json
from .structures import *
from .survey import pilot,MODES,on_ground,RailIndex,sample
from .links import out
from dataclasses import dataclass
from math import pi
from collections import Counter
DARK=(46,48,48)
RED=(178,55,39)
LIGHT=(226,218,189)
METAL=(126,131,131)
WIDTH=[0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98,1.54]
TYPES=('level_crossing','signal','buffer_stop','water_crane')
@dataclass
class Feature:
    f:object
    pos:tuple
    a:float
    typ:str
    attr:tuple=()

def track_at(g,align,reverse=False):
    i=align.index.nearest(g)
    if i is None:return
    # The UK surveying evidence includes some off-track railway objects.
    # Require a nearby single axis and orient the fixture tangent to it.
    q=align.paths[i]
    if q.geom_type!='LineString' or q.distance(g)>6: return
    u=q.project(g)
    t,v=(q.interpolate(d).coords[0]for d in (max(0,u-3),min(q.length,u+3)))
    if lens(t,v)<1.53:return
    a=atan2(v[1]-t[1],v[0]-t[0])
    return q.interpolate(u).coords[0],a+(pi if reverse else 0.),align.tags[i],u,q.length
def stations(final,align,platforms,structures):
    from .survey import PILOTS
    with RailIndex()as db:
        if final:
            fs={q.uid:q for q in db.query((65300,0,690000,999500),kinds=TYPES,states='active',surface_only=True,exact=False)}
        else:
            fs={}
            for x,y in PILOTS:
                for q in db.query((x-890,y-890,x+890,y+890),kinds=TYPES,states='active',surface_only=True):
                    if pilot(*q.geometry.coords[0]):fs[q.uid]=q
    points=[];taken=set();runs=[]
    surface=[v for v in fs.values() if v.geometry.geom_type=='Point' and on_ground(v)]
    lev=[v for v in surface if v.kind=='level_crossing']
    group=sh.STRtree([v.geometry for v in lev])
    roads=json.loads(out.read_bytes())['level']
    for f in surface:
        g=f.geometry;t=f.tags
        if t.get('indoor')=='yes':continue
        d=track_at(g,align,t.get('railway:signal:direction')=='backward')
        if d is None:continue
        c,a,tag,u,l=d
        if f.kind=='level_crossing':
            if f.uid not in roads:continue
            bar=t.get('crossing:barrier','')
            light=t.get('crossing:light')=='yes'
            choice=sorted(roads[f.uid],key=lambda p:(p[1],-lens(p[3],p[4])))
            if not choice:continue
            uid,k,w,aa,bb=choice[0]
            r=atan2(bb[1]-aa[1],bb[0]-aa[0])
            if abs(sin(r-a))<.37:continue
            shoulder=min(5.87,max(1.49,.5*w if .4<w<12. else WIDTH[k]))
            # Keep the flangeways and railheads across the tarmac. A
            # surface stamp below a road gets lost under the road layer.
            span=(shoulder+.72)/abs(sin(r-a))
            if span<13.5:
                gauge=.7175
                gauges=tag.dimensions.get('gauge_mm')
                if gauges and 420<=gauges[0]<=1580:gauge=gauges[0]*.0005
                if not gauges and tag.mode=='narrow_gauge':gauge=.358
                runs.append((c,a,r,span,gauge))
            if f.uid in taken or (not light and bar in ('','no','gate','gates','Gate')):continue
            # Two or more railway centrelines give as many crossing nodes,
            # but the gates bracket the whole intersection.
            start,end=0.,0.
            for j in group.query(g,predicate='dwithin',distance=24.5):
                x,y=lev[j].geometry.coords[0];dx=x-c[0];dy=y-c[1]
                if abs(-dx*sin(r)+dy*cos(r))>1.81:continue
                proj=dx*cos(r)+dy*sin(r)
                start=min(start,proj);end=max(end,proj);taken.add(lev[j].uid)
            gate=bar not in ('','no','gate','gates','Gate')
            double=bar.startswith('double')
            p=oriented(c,r)
            for side,delta in [(-1,start),(1,end)]:
                dist=4.32
                for i in range(12):
                    xy=p(delta+side*dist,-side*(shoulder+.63))
                    if not len(align.closest(sh.Point(xy),2.04)):break
                    dist+=.743
                else:continue
                for edge in ([-1.,1.] if double else [-1.]):
                    pos=p(delta+side*dist,side*edge*(shoulder+.63))
                    if len(align.closest(sh.Point(pos),2.04)):continue
                    if len(structures.query(sh.Point(pos),predicate='dwithin',distance=.11)):continue
                    w0=shoulder*(1.84 if bar in ('full','yes') else 1.01)+.47 if gate else 0
                    points.append(Feature(f,pos,r+(pi if side<0 else 0.),'road',(w0,edge,edge<0 and (light or bar in ('half','double_half','double-half')))))
        elif f.kind=='buffer_stop':
            if min(u,l-u)>1.75 or g.distance(sh.Point(c))>1.35:continue
            if u<l*.5:a+=pi
            points.append(Feature(f,c,a,'buffer'))
        elif f.kind=='water_crane':
            if not 1.25<g.distance(sh.Point(c))<5.8:continue
            points.append(Feature(f,g.coords[0],atan2(c[1]-g.y,c[0]-g.x),'crane'))
        elif f.kind=='signal':
            form=t.get('railway:signal:main:form',t.get('railway:signal:distant:form'))
            if form not in ('light','semaphore'):continue
            if t.get('railway:signal:direction') not in ('forward','backward'):continue
            # Some signals are mapped on the line, some beside it.
            p=oriented(c,a)
            variants=[]
            if 1.66<g.distance(sh.Point(c))<4.85:variants.append(g.coords[0])
            variants.extend([p(0.,d)for d in (2.448,2.105,-2.174,-2.554,3.17,-3.17)])
            for pos in variants:
                q=sh.Point(pos)
                if len(align.closest(q,1.897)) or len(structures.query(q,predicate='dwithin',distance=.374)):continue
                if len(platforms.query(q,predicate='dwithin',distance=.374)):continue
                points.append(Feature(f,pos,a,form));break
    return points,runs
def light_cluster(m,p,base,edge=1.):
    # Black signal board with a pale rim, three dark lenses facing the road.
    w=1.046;h=.908
    for d,col in ((.015,LIGHT),(.082,DARK)):
        pad(m,p,d,.0,.108,w-d,base+d*.42,base+h-d*.42,col,col,RENDER,RENDER,CLOSE)
    for y,z0,c in ((-.229,.62,(104,37,31)),(.229,.62,(104,37,31)),(.0,.256,(111,81,46))):
        pad(m,p,.158,y,.098,.218,base+z0-.1,base+z0+.1,c,DARK,RENDER,RENDER,CLOSE)
def barrier(m,a,base,stats):
    length,side,lights=a.attr;p=oriented(a.pos,a.a)
    if length>0.:
        pad(m,p,0,0,.67,.57,base-.311,base+1.,METAL,STEEL,RENDER,RENDER,CLOSE)
        pad(m,p,0.,0.,.698,.61,base+.673,base+.781,RED,RED)
        # An open crossing lets the simulation's traffic pass. Add the
        # diagonal counterweight to the roadside, never on a running rail.
        n=max(5,int(round(length/.628)))
        for k in range(n):
            def u(t):return z(p(0.,-side*(.156+.123*t*length)),base+.958+t*length*.992)
            beam(m,u(k/n),u((k+1)/n),.161,RED if k%2==0 else LIGHT,.139,CLOSE)
        beam(m,z(p(0.,.02),base+1.165),z(p(0.,side*.53),base+.763),.255,STEEL,.244,CLOSE)
        stats['barrier_arms']+=1
    if lights:
        q=oriented(p(1.124,-side*.023),a.a)
        frustum(m,q(0.),.113,base-.441,base+2.686,.098,STEEL,None,RENDER,CLOSE,5)
        light_cluster(m,q,base+2.245)
        stats['road_lights']+=1
def furniture(m,result,stats):
    items,runs=result
    if not items and not runs:return
    lines=[]
    points=[a.pos for a in items]
    for c,a,r,span,gauge in runs:
        p=oriented(c,a)
        for lateral in (gauge,-gauge):
            n=max(4,ceil(2*span/1.66))
            start=len(points)
            centre=-lateral*cos(a-r)/sin(a-r)
            points.extend(p(centre+span*(2*i/n-1),lateral)for i in range(n+1))
            lines.append((start,n))
    q=sample.evaluate(points)
    for i,n in lines:
        v=q[i:i+n+1]
        if np.any(v['pitch']<=0) or np.any(sample.deck(v)) or np.any(sample.shore(v)<-.255):continue
        h=v['z'].astype('f8')
        if np.max(abs(np.diff(h)))>.446:continue
        for j in range(n):
            a,b=points[i+j:i+j+2]
            p,l=frame(a,b)
            for w,d,colour in ((.214,.093,(52,50,47)),(.082,.132,(151,148,139))):
                edge(m,p,0,l,-w*.5,w*.5,h[j]+d,h[j+1]+d,colour,CLOSE)
        stats['flangeways']+=1
    for a,v in zip(items,q):
        if v['pitch']<=0 or sample.shore(v)<-.56 or sample.deck(v):continue
        b=float(v['z'])
        if a.typ=='road':
            barrier(m,a,b,stats)
            m.mask(*a.pos,a.a,.828,.807,b-.47,b+1.12,TREE|SOLID)
            continue
        p=oriented(a.pos,a.a)
        if a.typ=='buffer':
            for y in (-.676,.676):
                beam(m,z(p(-1.241,y),b+.11),z(p(0.,y),b+1.09),.168,STEEL,.188,CLOSE)
                beam(m,z(p(0.,y),b-.19),z(p(0.,y),b+1.07),.167,STEEL,.169,CLOSE)
            pad(m,p,0,0,.373,2.49,b+.87,b+1.19,RED,LIGHT,RENDER,RENDER,CLOSE)
            stats['buffer_stops']+=1
        elif a.typ=='crane':
            frustum(m,a.pos,.232,b-.53,b+3.974,.167,STEEL,METAL,RENDER,LOCAL,6)
            beam(m,z(p(0),b+3.72),z(p(2.512),b+3.63),.293,STEEL,.32,LOCAL)
            beam(m,z(p(2.52),b+3.73),z(p(2.52),b+2.777),.377,DARK,.384,CLOSE)
            stats['water_cranes']+=1
        else:
            old=a.typ=='semaphore'
            h=6.31 if old else 4.431
            frustum(m,a.pos,.134,b-.44,b+h,.106,LIGHT if old else STEEL,DARK,RENDER,CLOSE,5)
            if old:
                pad(m,p,0.,1.,.119,1.914,b+h-.762,b+h-.445,RED,RED)
                pad(m,p,0.,1.38,.158,.213,b+h-.778,b+h-.429,LIGHT,LIGHT)
                pad(m,p,0.,0.,.229,.36,b+h-.79,b+h-.167,DARK,DARK)
            else:
                pad(m,p,-.176,.0,.322,.687,b+h-1.472,b+h+.067,DARK,DARK)
                for i in range(3):
                    pad(m,p,-.4,0,.157,.235,b+h-1.195+.433*i,b+h-.948+.433*i,(59,64,63),DARK)
                pad(m,p,.153,.0,.556,1.071,b+h-1.963,b+h-1.879,METAL,STEEL)
            m.mask(*a.pos,a.a,.277,.276,b-.31,b+h,TREE|SOLID)
            stats[a.typ+'_posts']+=1
