"""Map physical jetty axes and pier outlines to walkways, floats and piles."""
from .domain import line_parts
from .seaside import level as promenade, PUBLIC
from ..model import *
from ..members import beam
from .. import sample
from ...native import ceh
from ...terrain import intersects
from ...houses.relief import scots
from math import ceil
import rasterio as rio
import zlib

IRON=(79,86,84);RAIL=(173,174,165);SALT=(198,196,181);RUBBER=(50,53,50)

class Evidence:
    def __init__(self):
        self.first=rio.open(SRC/'ceh/dsm.tif')
        self.wales=rio.open(SRC/'wales/wales_dsm.tif')if (SRC/'wales/wales_dsm.tif').exists()else None
    def surface(self,g):
        from ...native import scan
        x,y,r,t=g.bounds
        if r-x>2100 or t-y>2100:return
        w=ceil(max(r-x,t-y))+5
        x=int(x)-2;y=int(y)-2
        h=ceh(self.first,x,y,w)
        if self.wales and intersects((x,y,x+w,y+w),self.wales.bounds):
            a=scan(self.wales,x,y,w)
            h[np.isfinite(a)]=a[np.isfinite(a)]
        if y>510000:
            for pair in scots():
                if not intersects((x,y,x+w,y+w),pair['dtm']['bounds']):continue
                with rio.open(SRC/'scotland'/pair['dsm']['path']) as ds:
                    a=scan(ds,x,y,w)
                h[np.isfinite(a)]=a[np.isfinite(a)]
        if np.isfinite(h).sum()<21:return
        sh.prepare(g)
        u=np.arange(w)+.5
        mask=sh.contains_xy(g,x+u[None,:],y+u[:,None])
        h[~mask]=np.nan
        return (x,y,h)
    def close(self):
        self.first.close()
        if self.wales:self.wales.close()

def level(r,swath):
    # Find a continuous lower deck mode beneath the pier buildings.
    # The terrain under a deck may be a bare-earth model of the seabed.
    if r['uid']in PUBLIC:return promenade.height(r,swath)
    if r['afloat']:return r['z']+.518,'floating'
    total=r['geometry_length_m']or 0
    wide=r['geometry_width_m']or 0
    water=r['z'];salt=r['water_kind']=='tidal_water'or r['tidal']
    common=water+(.513 if r['afloat']else .76 if total<39 or not salt else 1.48)
    if total>108 and wide>6 and not r['afloat']:
        common=water+(4.75 if salt else 1.83)
    if swath is not None:
        x,y,grid=swath
        z=grid.ravel()
        valid=z[np.isfinite(z)&(z>water+.28)&(z<water+(11.6 if salt else 6.7))]
        if len(valid)>39:
            codes=np.round((valid-water)*5).astype('i4')
            support=np.bincount(codes)
            smooth=np.convolve(support,[.35,1,.35],'same')
            # Prefer the first substantial mode on an overbuilt deck.
            peaks=np.flatnonzero((smooth>=np.roll(smooth,1))&(smooth>=np.roll(smooth,-1))&
                             (smooth>max(17,smooth.max()*.43)))
            if len(peaks):
                k=peaks[0];flat=valid[np.abs(codes-k)<=1]
                value=float(np.median(flat))
                if len(flat)>max(17,len(valid)*.043)and value>water+.43:
                    return value,'mode'
    if not r['afloat']and total>69:
        h=r['terrain'];shore=sample.shore(h);ground=h['z'][(shore>=1.)&(shore<12)]
        if len(ground)>2:
            low=min(float(np.median(ground))+.145,water+8.6)
            common=max(water+.88,.77*low+.23*common)
    return common,'estimate'

def post(m,p,h,bottom,d,colour=IRON,lod=CLOSE):
    if h-bottom<.13:return
    beam(m,z(p,bottom),z(p,h),d,colour,lod=lod,cap=False)

def panel(m,p,q,h,w,depth,colour,material,layer=LOCAL):
    # Fascias and pale inset wear strip. No texture coordinate crosses
    # more than a hundred repeats before a fresh local origin is chosen.
    along,length=frame(p,q)
    a=along(0,-w*.5);b=along(length,-w*.5);c=along(length,w*.5);d=along(0,w*.5)
    m.face([z(e,h)for e in (a,b,c,d)],colour,material,layer,
           uv=[(0,0),(0,length/4),(w/4,length/4),(w/4,0)])
    edge=tone(colour,.805)
    for u,v in ((a,b),(b,c),(c,d),(d,a)):m.wall(u,v,h-depth,h,edge,RENDER,layer)
    m.segment(p,q,w,h-depth,h,SOLID|TREE)

def axial(m,r,top,colour,material):
    width=r['mapped_width_m']or (1.73 if r['afloat']else 1.81 if r['kind']=='jetty'else 2.38)
    width=min(18.,max(.81,width))
    total=0.
    for s in line_parts(r['geometry']):
        if s.length<1.4:continue
        c=s.simplify(.269)
        pts=list(sh.segmentize(c,105.).coords)
        for p,q in zip(pts,pts[1:]):
            if lens(p,q)<.16:continue
            along,length=frame(p,q);total+=length
            panel(m,p,q,top,width,.392 if r['afloat']else .448,colour,material)
            # Fixed wharves have piles in pairs. A floating marina
            # walkway is carried by short black floats, with guide posts.
            if r['afloat']:
                a=along(.021*length)
                b=along(.979*length)
                if length>1.8:beam(m,z(a,top-.469),z(b,top-.469),width*.912,RUBBER,.331,CLOSE)
            if length<2.1:continue
            k=max(1,ceil(length/(17. if r['afloat']else 9.)))
            for j in range(k):
                f=(j+.51)*length/k
                if r['afloat']:
                    p=along(f,.501*width*(1 if j%2 else -1))
                    post(m,p,top+1.04,r['z']-.65,.201,IRON,CLOSE)
                else:
                    for d in (-.381,.381):
                        post(m,along(f,width*d),top-.15,r['z']-.56,.268,IRON,
                             LOCAL if top-r['z']>2.45 else CLOSE)
    return total

def blocks(g,limit=271.):
    # Bound triangle spans for signed local position and UV packing.
    l,b,r,t=g.bounds
    if max(r-l,t-b)<limit:
        yield g
    else:
        for i in range(ceil((r-l)/limit)):
            for j in range(ceil((t-b)/limit)):
                panel=sh.box(l+i*limit,b+j*limit,l+(i+1)*limit,b+(j+1)*limit)
                yield from polygons(g.intersection(panel))

def sections(g,step):
    x,y,a,l,w=footprint(g)
    c=cos(a);s=sin(a)
    def pos(u,v):return (x+c*u-s*v,y+s*u+c*v)
    n=max(1,ceil(l/step))
    for j in range(n):
        v=l*((j+.5)/n-.5)
        line=sh.LineString([pos(v,-w*.5-.34),pos(v,w*.5+.34)])
        for bar in line_parts(g.intersection(line)):
            if bar.length<.32:continue
            yield bar.coords[0],bar.coords[-1],l/n

def platform(m,r,top,colour,material,public=False):
    width=r['geometry_width_m']or 1.72;L=r['geometry_length_m']or 0
    large=(L>=105. and width>=6.8) or public
    salt=r['water_kind']=='tidal_water' or r['tidal']
    layer=FAR if large and L>=138 and salt else LOCAL
    depth=.398 if r['afloat']else .731 if large else .456
    paint=(218,213,192) if public else tone(colour,.81)
    length=0.
    for poly in polygons(sh.orient_polygons(r['geometry'].simplify(.179 if public else .358))):
        if poly.area<1.5:continue
        for area in blocks(poly):
            if area.area>.007:m.plate(area,top,colour,material,layer,5.6)
        for ring in (poly.exterior,*poly.interiors):
            pts=list(sh.segmentize(ring,186.).coords)
            length+=ring.length
            for a,b in zip(pts,pts[1:]):
                if lens(a,b)<.078:continue
                m.wall(a,b,top-depth,top,paint,RENDER,layer)
                if public and lens(a,b)>1.07:
                    along,run=frame(a,b)
                    # A characteristic painted rim and iron railing.
                    for y,d,col in [(.18,.162,IRON),(.71,.074,RAIL),(1.08,.117,SALT)]:
                        beam(m,z(a,top+y),z(b,top+y),d,col,lod=LOCAL if y>1 else CLOSE)
                    n=ceil(run/3.21)
                    for j in range(n):post(m,along(run*j/n),top+1.13,top-.07,.113,RAIL,CLOSE)
        # Orient the contact bands across the actual cut; this preserves
        # most L-shaped swimming gaps in a large marina or pier.
        for p,q,w in sections(poly,6.6 if large else 9.2):
            along,span=frame(p,q)
            m.segment(p,q,w,top-depth,top,ALL if public else SOLID|TREE)
            if r['afloat']:
                post(m,along(.1*span),top+.94,r['z']-.63,.183,IRON)
                continue
            if span<.89:continue
            inset=min(.95,span*.23)
            n=max(2,ceil(span/10.))
            for i in range(n):
                t=inset+(span-2*inset)*i/(n-1)
                post(m,along(t),top-.11,r['z']-.86,.44 if large else .264,IRON,LOCAL if large else CLOSE)
            if public and span>3.5 and top>r['z']+2.25:
                a=along(inset);b=along(span-inset)
                h0=r['z']+.24;h1=top-.86
                beam(m,z(a,h0),z(b,h1),.153,IRON,lod=CLOSE)
                beam(m,z(b,h0),z(a,h1),.153,IRON,lod=CLOSE)
    return length
def build(m,r,survey,public=False):
    code=zlib.crc32(r['uid'].encode())
    finish=r['material'] or r['surface']
    material=RENDER if finish in ('plastic','concrete','paved','stone','asphalt')else BOARDS
    if public:material=BOARDS
    large=r['geometry_role']=='area' and (r['geometry_length_m']or 0)>93 and not r['afloat']
    area=r['geometry'].area
    if r['afloat']:colour=(158,149,126)if material==BOARDS else (149,149,141)
    elif public:colour=(164,146,121)
    elif large and (r['geometry_width_m']or 0)>24:
        material=RENDER;colour=(137,135,123)
    else:colour=(134,121,103)if material==BOARDS else (144,144,134)
    swath=survey.surface(r['geometry'])if public or (large and area>350) else None
    top,source=level(r,swath)
    r['top']=top;r['datum']=source
    colour=tone(colour,.887+.214*(code%181)/180)
    if r['geometry_role']=='axis':axial(m,r,top,colour,material)
    else:platform(m,r,top,colour,material,public)
    return swath
