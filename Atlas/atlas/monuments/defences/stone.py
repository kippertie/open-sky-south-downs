"""Low masonry, stepped ramparts and hollow measured wall walks."""
from .forms import *
from scipy.ndimage import median_filter
from scipy.spatial import cKDTree
from shapely import LineString,Point
# Broad local colour groups with small-stone variation in the shader.
NORTH=(144,137,125)
WELSH=(145,135,121)
GRIT=(144,128,112)
ISLE=(171,160,139)
SOLENT=(169,158,138)
COLD=(153,151,145)
TURF=(100,110,71)
FLARE=(173,150,132)
def passes(a,b,w=1.):
    return lens(a,b)>.01

def measured(f,points,minimum,maximum,quant=.72):
    """Local supported peak on a 3–4 metre sample, in ODN."""
    xy=np.asarray(points)
    # Include 4–12 independent cells, so an isolated lidar spike cannot
    # produce an extra turret at a corner or swath boundary.
    x,y=(xy-[f.x+.5,f.y+.5]).T
    i,j=np.meshgrid(np.arange(-2,3),np.arange(-2,3))
    xx=np.rint(x).astype(int)[:,None]+i.reshape(1,25)
    yy=np.rint(y).astype(int)[:,None]+j.reshape(1,25)
    dist=(x[:,None]-xx)**2+(y[:,None]-yy)**2
    xx=np.clip(xx,0,f.n-1);yy=np.clip(yy,0,f.n-1)
    z=f.d[yy,xx];h=f.h[yy,xx]
    ok=(dist<4.66)&(h>minimum)&(h<=maximum)
    z=np.sort(np.where(ok,z,-99.),axis=1)
    cnt=ok.sum(axis=1)
    k=np.clip(24-np.rint((1-quant)*np.maximum(0,cnt-1)).astype(int),0,24)
    out=z[np.arange(len(x)),k]
    return np.where(cnt>=2,out,np.nan)

def shell(m,f,source,col,kind='shell',merlons=True,foot=1.37,limit=43.,default=7.,level=None,roof=None,inner=None,texture=FLINT,detail=FAR,clip=None):
    """Produce all ring surfaces at the same sampled heights, including
    the sides of open courtyards. Narrow raised ribbons retain genuine gaps.
    """
    p=sh.orient_polygons(sh.segmentize(source,2.47 if kind!='casemate'else 4.48))
    if p.area<.62:return
    points=[(float(x),float(y))for x,y in sh.get_coordinates(p)]
    floors=np.array([f.floor(q)for q in points])
    if level is None:
        values=measured(f,points,foot*.67,limit,.70 if kind=='casemate' else .69)
        ok=np.isfinite(values)
        if np.count_nonzero(ok)>1:
            dst,idx=cKDTree(np.array(points)[ok]).query(np.array(points)[~ok])
            values[~ok]=np.where(dst<3.7,values[ok][idx],floors[~ok]+default)
        else:values[:]=floors+default
    else:values=np.full(len(points),level)
    if clip:values=np.clip(values,clip[0],clip[1])
    values=np.clip(values,floors+foot,floors+limit)
    top={};base={};n=0
    for index,ring in enumerate([p.exterior,*p.interiors]):
        coords=list(ring.coords)
        qty=len(coords)-1
        drop=.28 if merlons else .12
        strip=values[n:n+qty]
        if level is None and qty>=5:
            steady=median_filter(strip,size=3,mode='wrap')
            edge=steady*.67+strip*.33
            if kind=='casemate':
                median=np.median(strip)
                edge=.76*edge+.24*median
        else:edge=strip
        for j,v in enumerate(coords[:-1]):
            k=n+j
            bend=.125*stable(v,j) if level is None and kind!='casemate' else 0.
            base[v]=floors[k]
            top[v]=max(float(floors[k])+.72,float(edge[j])-drop+bend)
        n+=qty+1
    for j,r in enumerate([p.exterior,*p.interiors]):
        path=list(r.coords);d=0.
        inward=inner if inner is not None else tone(col,.85)
        for k,(a,b) in enumerate(zip(path,path[1:])):
            if not passes(a,b):continue
            l=lens(a,b)
            floor0=base[a];floor1=base[b]
            # Small negative skirt also seats against the overview terrain.
            hd=(top[a],top[b]);lo=(floor0-4.8,floor1-4.8)
            body=tone(inward if j else col,.96+.081*stable(a,2.))
            m.wall(a,b,lo,hd,body,texture,detail,5.43,d)
            mid=.5*(floor0+floor1)
            if l>.54:
                facade(m,a,b,mid,hd,body,kind,d,merlons,j==0)
            d+=l
    # Preserve the texture phase across cap triangles.
    for triangle in tri(p):
        cap=roof or (tone(col,1.07) if min(top[q] for q in triangle)-min(base[q]for q in triangle)>3.5 else tone(col,.82))
        m.face([z(q,top[q])for q in triangle],cap,TAR if roof==LEAD else FLINT,detail,
               uv=[(x/5.3,-y/5.3)for x,y in triangle])
    return float(min(floors)),float(max(top.values()))

def footprint_mask(m,f,p,depth=1.32,whole=False,extra=0.):
    """Short local solids, no rectangular collision spanning an open ward."""
    x,y,a,l,w=footprint(p)
    if whole:
        b=f.floor((x,y));m.mask(x,y,a,l+extra*2,w+extra*2,b-5.,b+44.,ROOF|TREE)
    for ring in [p.exterior,*p.interiors]:
        coords=list(sh.segmentize(ring.simplify(.81),9.92).coords)
        if len(coords)<2:continue
        mids=[between(u,v,.5)for u,v in zip(coords,coords[1:])]
        z0=measured(f,mids,1.,50.)
        for j,(u,v)in enumerate(zip(coords,coords[1:])):
            if lens(u,v)<.48:continue
            h=f.floor(mids[j])
            top=float(z0[j])if np.isfinite(z0[j])and z0[j]>h+.5 else h+3.3
            m.segment(u,v,depth+1.97,h-2.7,top+.25,TREE|ROOF)
            m.segment(u,v,depth,h-2.7,top,SOLID)

def strip(m,f,geom,col,w=1.56,lo=2.3,hi=9.5,default=4.2,merlons=False,tag='ruin',constant=None):
    # Handle thin linear alignments explicitly. Height returns on such
    # surfaces are patchy. Reject a sudden isolated jump into a tree.
    if geom.is_empty:return
    for line in sh.get_parts(geom):
        if line.geom_type not in ('LineString','LinearRing')or line.length<.68:continue
        q=list(sh.segmentize(line.simplify(.23),3.65).coords)
        ground=np.array([f.floor(pt)for pt in q])
        h=measured(f,q,.96,hi+2.5,.7)-ground
        if constant is not None:h[:]=constant
        valid=np.isfinite(h)&(h>=lo*.65)&(h<hi+2)
        h=np.clip(np.where(valid,h,default),lo,hi)
        if len(h)>3:h=.72*median_filter(h,size=3,mode='nearest')+.28*h
        top=ground+h;d=0
        coat=tone(col,1.13)
        for j,(a,b)in enumerate(zip(q,q[1:])):
            if lens(a,b)<.087:continue
            at,L=frame(a,b)
            A=at(-.08,-w/2);B=at(L+.08,-w/2)
            t=(top[j],top[j+1]);base=(ground[j]-3.,ground[j+1]-3.)
            band(m,A,B,base,t,w,col,coat,FAR if np.max(t)-np.max(base)>7.6 else LOCAL)
            m.segment(a,b,w+1.47,min(base),max(t),TREE|ROOF)
            m.segment(a,b,w,min(base),max(t),SOLID)
            if L>.85:
                facade(m,A,B,ground[j],t,col,tag,d,merlons)
                if w>1.38:facade(m,at(L+.08,w/2),at(-.08,w/2),ground[j],t[::-1],col,tag,d,False,False)
            d+=L

def building(m,f,p,col,hint=None,kind='military',force=None):
    if p.area<4.:return
    g,z0=f.sample(p,-.22)
    x,y,a,l,w=footprint(p)
    if w<1.45 or l<2.05:return
    if not len(g):
        g=np.array([f.floor((x,y))])
        z0=g+float(hint or 5.4)
    b=float(np.median(g));rise=z0-g
    useful=z0[(rise>=1.6)&(rise<20.)]
    if not len(useful) and not hint:return
    roof=force or (float(np.percentile(useful,70))if len(useful) else b+float(hint))
    if roof-b<1.66:roof=b+2.92
    if roof-b>15.:roof=b+max(5.,min(13.,float(hint or 8.6)))
    if kind=='military' and p.area>210 and min(l,w)>8. and len(useful)>30:
        # The forts include surviving pitched accommodation blocks. Use
        # their measured eave-to-apex range when the plan is compact.
        width=float(np.ptp(np.percentile(useful,[22,88])))
        if 1.44<width<4.55 and p.area>.83*l*w and l<89. and w<31. and roof-b>4.5:
            top=roof+.36
            pitch=min(width*1.15,w*.26,top-b-2.32)
            ps=quad((x,y),a,l,w)
            u=(cos(a),sin(a))
            c=between(ps[0],ps[3],.5);d=between(ps[1],ps[2],.5)
            for j in range(4):
                A,B=ps[j],ps[(j+1)%4]
                m.wall(A,B,b-4.,top-pitch,col,BRICK,LOCAL)
                if j%2:
                    m.face([z(A,top-pitch),z(B,top-pitch),z(d if j==1 else c,top)],col,BRICK)
                else:
                    m.face([z(A,top-pitch),z(B,top-pitch),z(c if j else d,top),z(d if j else c,top)],LEAD,SLATE)
                    facade(m,A,B,b,(top-pitch,top-pitch),col,kind)
            m.mask(x,y,a,l+.41,w+.53,b-4.,top,ALL)
            return
    for q in parts(p.simplify(.26)):
        result=shell(m,f,q,col,kind,False,level=roof,roof=LEAD,texture=BRICK,detail=LOCAL)
        if not result:continue
        if q.area>.67*l*w:m.mask(x,y,a,l+.81,w+.84,b-4.,roof+.36,ALL)
        else:footprint_mask(m,f,q,1.21)

