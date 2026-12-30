"""Masonry, windows and roofs. Distances are metric, with the same material
indices used by Ridge.hpp and the stone buildings of the Downs."""
from .model import *
from .land import height
import zlib
from math import ceil,sqrt,pi
STONE=(172,164,149)
ASHLAR=(196,184,158)
LEAD=(89,97,104)
DARK=(58,60,63)
IRON=(91,87,78)
GLASS=(77,90,97)
WHITE=(220,219,208)
RED=(172,64,43)
PALE=(196,197,187)
def hashkey(t):return zlib.crc32(t.uid.encode())
def colours(t):
    seed=hashkey(t)
    x,y=t.easting,t.northing
    # Local masonry and roof traditions with weathering shared between
    # connected components. Explicit materials take precedence.
    stone=[(162,156,145),(158,153,145),(167,163,151),(172,166,152)]
    clay=[(121,73,53),(111,71,61),(132,88,74),(96,69,61)]
    slate=[(90,92,90),(97,101,106),(84,85,93),(79,82,86)]
    wm=t.tags.get('building:material','')
    rm=t.tags.get('roof:material','')
    if y>549000 or x<295000:stone=[(155,151,141),(150,146,143),(133,132,129),(165,164,161)]
    if x<433000 and x>321000 and 120000<y<253000:stone=[(193,172,135),(181,165,140),(186,174,148),(198,181,141)]
    if 465000<x<595000 and 92000<y<149000:stone=[(154,150,143),(165,162,155),(171,166,159),(139,138,133)]
    if t.kind in ('highrise','industrial','industrial_site','grandstand'):
        material=RENDER;wall=(179,177,169)
    elif wm in ('brick','red_brick') or (not wm and t.kind not in ('church','abbey','cathedral','religious_tower','minster','castle') and x>428000 and seed%4!=0):
        material=BRICK;wall=[(141,92,75),(155,105,76),(129,85,76),(143,107,82)][seed%4]
    elif wm in ('concrete','stucco','plaster','render','glass'):
        material=RENDER;wall=(195,189,174) if wm!='glass' else (137,153,157)
    else:material=FLINT;wall=stone[seed%4]
    if rm in ('lead','metal','zinc','copper'):roof=((95,137,121)if rm=='copper' else LEAD);roof_tile=ZINC
    elif rm in ('tile','roof_tiles','tiles','terracotta') or (not rm and x>423000 and y<330000 and seed%3==0):
        roof=clay[(seed>>5)%4];roof_tile=CLAY
    else:roof=slate[(seed>>6)%4];roof_tile=SLATE
    return wall,roof,material,roof_tile
def quad(c,a,l,w):
    u,v=cos(a),sin(a)
    return [(c[0]+x*u-y*v,c[1]+x*v+y*u)for x,y in ((-l/2,-w/2),(l/2,-w/2),(l/2,w/2),(-l/2,w/2))]
def low_box(m,pts,base,top,col=STONE,cap=LEAD,tile=FLINT,lid=SLATE,lod=LOCAL):
    for a,b in zip(pts,pts[1:]+pts[:1]):
        m.wall(a,b,base,top,col,tile,lod)
    if cap:m.face([z(q,top)for q in pts],cap,lid,lod)
def frustum(m,c,r,b,h,s,col,top=None,tile=FLINT,lod=LOCAL,sides=10,angle=0,ao=True):
    def ring(radius):
        return [(c[0]+radius*cos(angle+tau*i/sides),c[1]+radius*sin(angle+tau*i/sides))for i in range(sides)]
    a=ring(r);t=ring(s);d=0
    for j in range(sides):
        k=(j+1)%sides
        p,q=a[j],a[k];u,v=t[j],t[k]
        e=d+lens(p,q)
        m.face((z(p,b),z(q,b),z(v,h),z(u,h)),col,tile,lod,uv=[(d/4,-b/4),(e/4,-b/4),(e/4,-h/4),(d/4,-h/4)],base=2 if ao else 0)
        d=e
    if top and s>.04:
        for i,j in zip(t,t[1:]+t[:1]):m.face((z(c,h),z(i,h),z(j,h)),top,tile,lod)
def arch(m,p,d,w,b,h,col=ASHLAR,lod=CLOSE,depth=.16,rose=False):
    # Recessed lancets and a light stone order with a projecting sill.
    if h<=b+.42:return
    r=w*.5;z0=h-min(r*1.22,.46*(h-b))
    m.pane(p(d-r,-depth),p(d+r,-depth),b,h,(176,174,165),ARCH,lod)
    if w<1.25:return
    for i in (-1,1):
        a=d+i*r
        m.wall(p(a-.08,-depth-.09),p(a+.08,-depth-.09),b-.07,z0,tone(col,.93),FLINT,lod,ao=False)
    m.wall(p(d-r-.18,-depth-.12),p(d+r+.18,-depth-.12),b-.17,b+.02,col,FLINT,lod,ao=False)
    if rose or w>=1.62:
        for i in ((-.32,.32)if w>2.16 else (0.,)):
            m.wall(p(d+i*r-.05,-depth-.07),p(d+i*r+.05,-depth-.07),b,z0+.07,tone(col,.82),FLINT,lod,ao=False)
def coping(m,pts,h,w=.22,col=ASHLAR,lod=LOCAL):
    for a,b in zip(pts,pts[1:]+pts[:1]):
        if lens(a,b)<.1:continue
        p,L=frame(a,b)
        m.wall(p(-.11,-.11),p(L+.11,-.11),h-w,h,col,FLINT,lod,ao=False)
def tower(m,c,a,l,w,lo,high,stone=STONE,tile=FLINT,body=None,lod=LOCAL,rich=False,crenel=True,spire=False):
    l=max(2.,l);w=max(2.,w);body=body or high
    if min(body,high)<lo+1.:return
    hw=min(l,w)
    pts=quad(c,a,l,w);shade=tone(stone,.75)
    trim=tone(stone,1.11)
    rise=min(2.1,hw*.145) if not spire else .26
    roof=body-rise*.79
    low_box(m,pts,lo,roof,stone,LEAD,tile,ZINC,lod)
    m.mask(*c,a,l,w,lo,body,ALL)
    casing=quad(c,a,l+.4,w+.4)
    coping(m,casing,roof-.05,.29,trim,LOCAL)
    h=body-lo
    if spire:
        r=hw*.52
        frustum(m,c,r,body-.36,high,.045,(86,94,101),None,SLATE,lod,8,a+pi/8)
        for q in (.1,.38,.66,.82):
            m.mask(*c,a,2*r*(1-q*.90),2*r*(1-q*.90),body-.18+q*(high-body),body+(1.-(1-q)*.6)*(high-body)+.09,SOLID)
    if hw>=4.2:
        for u,v in zip(pts,pts[1:]+pts[:1]):
            p,L=frame(u,v)
            slots=max(1,min(4,int(L/2.65)))
            for i in range(slots):
                x=L*(i+1)/(slots+1)
                arch(m,p,x,min(1.54,.69*L/(slots+1)),roof-min(.32*h,6.1),roof-1.,trim,LOCAL)
            if h>=14 and L>4.1:
                arch(m,p,L*.5,.72,lo+.26*h,lo+.39*h,trim)
            if crenel and not spire:
                m.wall(u,v,roof-.06,roof+.44*rise,stone,tile,lod,ao=False)
                n=max(3,min(12,round(L/1.38)))
                for i in range(n):
                    t=p((i+.48)*L/n,.14)
                    low_box(m,quad(t,atan2(v[1]-u[1],v[0]-u[0]),.53*L/n,.42),roof+.36*rise,body,stone,trim,tile,FLINT,LOCAL)
        for u in pts:
            r=min(.75,hw*.071)
            q=quad(u,a,1.5*r,1.5*r)
            low_box(m,q,lo,body+.11,stone,trim,tile,FLINT,LOCAL)
            if rich:
                frustum(m,u,.75*r,body+.07,body+3.05*r,.04,trim,None,FLINT,LOCAL,4,a+pi/4)
        if rich or h>19:coping(m,pts,roof-min(.35*h,7.75),.31,trim)
    if not spire and high>body+.3:frustum(m,c,hw*.36,body-.18,high,.19,LEAD,(99,98,95),ZINC,lod,8,a)
def regular_windows(m,p,L,base,eave,floors):
    if eave-base<2.6 or L<2.5:return
    n=max(1,min(32,round(L/3.36)));w=min(1.7,.47*L/n)
    g=(eave-base)/floors
    for k in range(min(floors,8)):
        for i in range(n):
            d=L*(i+.5)/n;b=base+g*(k+.26);h=base+g*(k+.81)
            m.pane(p(d-.5*w,-.125),p(d+.5*w,-.125),b,h,(164,166,163),SASH if L>12 else CASEMENT,CLOSE)
def assembly(m,poly,base,lo,eave,top,c,a,width,palette,lod=LOCAL,sacred=False,rich=False,window=True):
    """Two continuous planes meet along a physical ridge line. Split the
    facade at that line too, to avoid a triangle through either gable.
    Holes of courts, cloisters and halls are respected by the cap."""
    stone,roof,tile,cover=palette
    u,v=cos(a),sin(a);cx,cy=c;radius=max(2.2,width*.5)
    def offset(p):return -(p[0]-cx)*v+(p[1]-cy)*u
    def at(p):return eave+(top-eave)*max(0,1-abs(offset(p))/radius)
    def uv(p):return (((p[0]-cx)*u+(p[1]-cy)*v)/5.,-offset(p)*sqrt(1.+((top-eave)/radius)**2)/5.)
    flat=top-eave<.25
    poly=sh.orient_polygons(poly)
    along=sh.LineString([(cx-1300*u,cy-1300*v),(cx+1300*u,cy+1300*v)])
    for r in (poly.exterior,*poly.interiors):
        pts=list(r.coords);d=0
        for x,y in zip(pts,pts[1:]):
            if lens(x,y)<.05:continue
            p,L=frame(x,y)
            a0,a1=offset(x),offset(y)
            levels=[x,y]
            if not flat and a0*a1<0:levels.insert(1,between(x,y,a0/(a0-a1)))
            for r0,r1 in zip(levels,levels[1:]):
                m.wall(r0,r1,lo,(at(r0),at(r1)),stone,tile,lod,offset=d)
                d+=lens(r0,r1)
                if lens(r0,r1)>1.4:
                    p1,w=frame(r0,r1)
                    m.wall(p1(0,-.105),p1(w,-.105),(at(r0)-.18,at(r1)-.18),(at(r0)+.06,at(r1)+.06),tone(roof,.79),ZINC,CLOSE,ao=False)
            if sacred and L>3.15 and eave>base+3:
                n=min(12,max(1,round(L/4.8)))
                for i in range(n):
                    t=(i+.5)*L/n;w=min(2.15,.65*L/n)
                    arch(m,p,t,w,base+.29*(eave-base),eave-.62,tone(stone,1.1))
                if rich and L>6.2:
                    for i in range(n+1):
                        pt=p((i+.05)*L/(n+.1),-.28);q=quad(pt,atan2(y[1]-x[1],y[0]-x[0]),.68,.88)
                        low_box(m,q,lo,eave-.41,tone(stone,1.07),stone,FLINT,FLINT,CLOSE)
            elif window and not sacred:regular_windows(m,p,L,base,eave,min(8,max(1,int((eave-base+.6)/3.05))))
    if flat:m.plate(poly,top,roof,cover,lod,6.)
    else:
        from shapely.ops import split
        for part in polygons(split(poly,along)):
            for tri0 in tri(part):
                m.face([z(pt,at(pt))for pt in tri0],roof,cover,lod,uv=[uv(pt)for pt in tri0])
        for line in sh.get_parts(poly.intersection(along)):
            if line.geom_type!='LineString' or line.length<.75:continue
            x,y=line.coords[0],line.coords[-1]
            q=quad(between(x,y,.5),a,lens(x,y)+.18,.29)
            low_box(m,q,top-.17,top+.19,tone(roof,1.13),tone(roof,1.1),cover,cover,CLOSE)
    # Supply smaller slabs around the true shape instead of one large
    # blocker spanning an open courtyard or a transept's outer corners.
    dims=footprint(poly)
    if poly.area>.81*dims[3]*dims[4] and not len(poly.interiors):
        m.mask(*dims,lo,eave,ALL)
        if not flat:m.mask(cx,cy,a,dims[3],dims[4]*.52,eave-.1,top,SOLID)
    else:
        from shapely.affinity import rotate
        straight=rotate(poly,-a,origin=c,use_radians=True)
        l,b,r,t=straight.bounds
        step=(t-b)/max(1,min(40,ceil((t-b)/3.)))
        for j in range(max(1,min(40,round((t-b)/step)))):
            q=b+(j+.5)*step
            for part in sh.get_parts(sh.LineString([(l-.2,q),(r+.2,q)]).intersection(straight)):
                if part.geom_type!='LineString'or part.length<.18:continue
                i=.5*(part.bounds[0]+part.bounds[2])
                x=cx+(i-cx)*u-(q-cy)*v;y=cy+(i-cx)*v+(q-cy)*u
                m.mask(x,y,a,part.length,step,lo,at((x,y)),ALL)
