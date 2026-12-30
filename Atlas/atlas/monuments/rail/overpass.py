"""Constrain raised station footways with two platforms and a running line.
Reject concourse mazes, underground connectors and roads near the station.
"""
from .structures import *
from .links import out
from .survey import pilot
from itertools import combinations
import json

def search(decks,platforms,align,final):
    data=json.loads(out.read_bytes())
    used=[]
    for uid,(kind,width,points)in data['paths'].items():
        if not final and not pilot(*points[0]):continue
        if kind<10 or width>8.6:continue
        g=sh.LineString(points)
        if g.length>102. or g.length<5.8:continue
        ids=platforms.query(g,predicate='dwithin',distance=1.84)
        if len(ids)<2:continue
        close=align.closest(g,.42)
        if not len(close):continue
        rails=sh.union_all(align.paths[close])
        # Ignore rotated stair treads at the end of the way. The central
        # section has to cross at least one actual rail alignment.
        pts=list(sh.simplify(g,.339).coords)
        parts=[(lens(a,b),a,b)for a,b in zip(pts,pts[1:])if lens(a,b)>4.8 and sh.intersects(sh.LineString([a,b]),rails)]
        if not parts:continue
        _,a,b=max(parts);p,length=frame(a,b)
        across=sh.LineString([p(-1.5),p(length+1.5)])
        options=[]
        for j in ids:
            d=decks[j]
            for s in sh.get_parts(across.intersection(d.poly)):
                if s.length<.77 or s.geom_type!='LineString':continue
                u,v=sorted((across.project(sh.Point(c))-1.5 for c in (s.coords[0],s.coords[-1])))
                options.append((u,v,int(j)))
        choices=[]
        for (x,r,i),(l,y,j)in combinations(sorted(options),2):
            if i==j or l-r<2.57 or y-x>88. or min(r-x,y-l)<.95:continue
            if not rails.intersects(sh.LineString([p(r),p(l)])):continue
            t=r-min((r-x)*.58,2.41);u=l+min((y-l)*.58,2.41)
            if min(sh.distance(rails,sh.Point(p(z))) for z in [t,u])<1.89:continue
            choices.append((u-t,t,u,i,j))
        if not choices:continue
        _,t,u,i,j=max(choices)
        if not 5.18<u-t<=89.:continue
        q=sh.LineString([p(t),p(u)])
        if any(line.distance(q)<2.64 for line in used[-22:]):continue
        def level(d,at):
            return float(d.z[np.argmin(np.linalg.norm(d.xy-at,axis=1))])
        ds=(decks[i],decks[j])
        low,high=level(ds[0],p(t)),level(ds[1],p(u))
        if abs(low-high)>2.41:continue
        used.append(q)
        yield (uid,p(t),p(u),low,high,ds,min(3.685,max(1.645,width or 2.17)))
def landings(item):
    uid,start,end,z0,z1,ds,w=item
    a=atan2(end[1]-start[1],end[0]-start[0])
    for v in (start,end):
        p=oriented(v,a)
        yield sh.Polygon([p(i*w*.52,j*10.52)for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))])
def stairs(m,c,a,base,z1,w,g,colour,buildings,stats,side0):
    """Place a straight stair on the longer usable platform edge.
    Keep the stair sloping and open under the treads. Use a short glazed
    lift tower instead against a station wall or at a narrow island.
    """
    q=oriented(c,a);span=(z1-base)*1.483
    opts=[]
    for sign in (-1.,1.):
        cells=sh.Polygon([q(x,sign*y)for x,y in [(-.87,.8),(.87,.8),(.87,span+1.74),(-.87,span+1.74)]])
        ok=cells.intersection(g).area/cells.area
        if len(buildings.query(cells,predicate='intersects')):ok*=.47
        opts.append((ok,sign))
    share,sign=max(opts)
    # A raised landing is supported even if the overpass is under a wider
    # canopy with its staircase enclosed inside the waiting room.
    if share<.86:
        pad(m,q,0,0,w*.983,w*.95,base-.7,z1+.967,colour,None,RENDER,lod=LOCAL)
        pad(m,q,0,0,w,w,z1+.85,z1+2.54,(115,126,132),STEEL,PANES,ZINC,LOCAL)
        pad(m,q,0,0,w+.19,w+.166,z1+2.48,z1+2.66,colour,STEEL,RENDER,ZINC)
        m.mask(*c,a,w,w,base-.46,z1+2.57,SOLID|TREE)
        stats['enclosed_landings']+=1
        return
    # Return the guardrail around the exposed edge of each landing.
    u=-sign*.5*w
    beam(m,z(q(-.5*w,u),z1+1.237),z(q(.5*w,u),z1+1.237),.113,colour,.129,LOCAL)
    beam(m,z(q(-.5*w,u),z1+.572),z(q(.5*w,u),z1+.572),.091,colour,.082,CLOSE)
    for side in (-1.,1.):
        for edge in (-1.,1.):
            leg=q(.36*w*side,edge*.36*w)
            beam(m,z(leg,base-1.16),z(leg,z1-.092),.18,colour,.18,LOCAL)
        beam(m,z(q(.36*w*side,-.36*w),base+.16),z(q(-.36*w*side,-.36*w),z1-.33),.085,colour,.099,CLOSE)
    outward=(-.5 if side0<0 else .5) * w
    for width in (outward,.0):
        for t in ((-w*.5,0.,w*.5)if width else (u,)):
            beam(m,z(q(width,t),z1-.28),z(q(width,t),z1+1.267),.109,colour,.122,LOCAL)
    for h in (.6,1.241):
        beam(m,z(q(outward,-w*.5),z1+h),z(q(outward,w*.5),z1+h),.117,colour,.117,LOCAL)
    stair=oriented(c,a+sign*tau*.25)
    run=w*.5
    n=max(18,round((z1-base)/.176))
    pad(m,stair,run+span*.5,0,span,1.498,base-.084,base+.044,STEEL,None,RENDER,RENDER,CLOSE)
    def pos(frac,off,h=0.):return z(stair(run+frac*span,off),z1+(base-z1)*frac+h)
    for side in (-.866,.866):
        beam(m,pos(0,side,-.071),pos(1,side,-.071),.133,colour,.29,LOCAL)
        for h in (.54,1.026):beam(m,pos(0,side,h),pos(1,side,h),.066,colour,.083,CLOSE)
        for i in range(7):beam(m,pos(i/6,side),pos(i/6,side,1.037),.072,colour,.072,CLOSE)
    for k in range(n):
        x,y=k/n,(k+1)/n
        m.face([pos(x,-.862),pos(y,-.862,(z1-base)/n),pos(y,.862,(z1-base)/n),pos(x,.862)],STONE,ZINC,LOCAL)
        m.wall(stair(run+y*span,-.866),stair(run+y*span,.866),z1-y*(z1-base),z1-x*(z1-base),colour,ZINC,CLOSE)
    for k in range(5):
        i=k/5;end=(k+1)/5
        m.mask(*stair(run+span*(i+end)/2),a+tau*.25,span/5,1.78,z1-end*(z1-base)-.22,z1-i*(z1-base)+1.,SOLID|TREE)
    stats['stair_flights']+=1

def bridge(m,item,buildings,stats):
    uid,start,end,z0,z1,ds,w=item
    a=atan2(end[1]-start[1],end[0]-start[0])
    p,L=frame(start,end)
    old=any(d.heritage for d in ds)
    closed=uid=='1452316826' or (not old and len(buildings.query(sh.LineString([start,end]),predicate='dwithin',distance=.45))>1)
    floor=max(z0,z1)+(4.69 if old else 5.41)
    steel=primary(ds[0].feature) if old else (82,96,97)
    if uid=='1452316826':w=3.03
    half=w*.5
    pad(m,p,L/2,0,L+w,w,floor-.452,floor,steel,(164,157,143),RENDER,ZINC,LOCAL)
    pad(m,p,L/2,0,L+w,w,floor-.457,floor-.421,STEEL,STEEL,RENDER,ZINC,CLOSE)
    m.mask(*p(L*.5),a,L+w,w+.774,floor-.46,floor+(2.74 if closed else 1.34),TREE|SOLID|ROOF|DECK)
    if closed:
        # A generalised plan sometimes unites the terminal, canopies and
        # overhead enclosure as one building with a transverse wing.
        m.mask(*p(L*.5),a,L,w+2.6,floor-.56,floor+2.68,ROOF)
        pitched(m,oriented(p(.5*L),a),-L/2-half-.14,L/2+half+.14,w+.372,floor+2.49,.537,(110,119,120),ZINC,STEEL)
        stats['covered_bridges']+=1
    n=max(4,round(L/1.834))
    for s in (-half,half):
        beam(m,z(p(0,s),floor-.329),z(p(L,s),floor-.329),.181,steel,.442,LOCAL)
        beam(m,z(p(0,s),floor+1.276),z(p(L,s),floor+1.276),.144,steel,.118,LOCAL)
        if closed:
            m.wall(p(0,s),p(L,s),floor-.04,floor+.96,STONE,BOARDS,LOCAL)
            m.wall(p(L,s),p(0,s),floor-.04,floor+.96,STONE,BOARDS,LOCAL)
        for k in range(n):
            x=k*L/n;y=(k+1)*L/n
            h=2.515 if closed else 1.282
            beam(m,z(p(x,s),floor-.047),z(p(x,s),floor+h),.129,steel,.152,LOCAL)
            if closed:
                m.pane(p(x,s),p(y,s),floor+.94,floor+2.434,(93,111,123),CASEMENT,LOCAL)
                m.pane(p(y,s),p(x,s),floor+.94,floor+2.434,(93,111,123),CASEMENT,LOCAL)
            else:
                for o in (0,1):
                    beam(m,z(p(x,s),floor+.105+o*1.105),z(p(y,s),floor+1.21-o*1.105),.089,CREAM if old else steel,.083,CLOSE)
    for c,d,z2 in zip((start,end),ds,(z0,z1)):
        stairs(m,c,a,z2,floor,w,d.poly,steel,buildings,stats,-1 if c==start else 1)
    stats['footbridges']+=1
