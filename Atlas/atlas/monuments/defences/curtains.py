"""Measured stonework and independently mapped gate towers and walls."""
from .towers import *
from ..land import block
from ...native import read,HOME
from functools import lru_cache
@lru_cache(3)
def roads(x,y):
    db,_=read(HOME/'layers',x,y)
    routes=[]
    for k,w in ((1,6),(2,5),(3,4),(4,3.65),(5,3.13),(6,2.87),(7,2.79),(8,2.47),(9,1.92),(16,2.),(17,2.61),(18,2.58)):
        if k not in db:continue
        g,_,tags,_=db[k]
        if k>10:take=g
        else:take=g[(tags&2)==0]
        if len(take):routes.append((sh.STRtree(take),w))
    return routes
def holes(g):
    x,y=g.centroid.coords[0]
    routes=[]
    for tree,w in roads(*block(x,y)):
        ids=tree.query(g,predicate='intersects')
        if not len(ids):continue
        selected=tree.geometries[ids]
        routes.extend(sh.buffer(selected,w+.65,quad_segs=2,cap_style='square'))
    return sh.union_all(routes) if routes else sh.Polygon()

def town(m,f,p,col):
    g=holes(p)
    base=p.difference(g)
    for q in parts(base):
        levels=shell(m,f,q,col,'walk',True,4.47,13.45,6.9,roof=tone(col,1.18))
        footprint_mask(m,f,q,1.82)
    if g.is_empty:return
    # Only short confirmed gaps receive a lintel. Retain later wide
    # road breaches instead of spanning the town with a false roof.
    for gate in parts(p.intersection(g)):
        x,y,a,l,w=footprint(gate)
        if l>14.5 or l<2.1 or w>6.75:continue
        g0=f.floor((x,y))
        if w<1.3:continue
        q=gate.buffer(.18,quad_segs=2)
        m.block(q,g0+4.97,g0+6.65,col,STONE,FLINT,FLINT,LOCAL)
        m.mask(x,y,a,l,w,g0+4.97,g0+6.65,SOLID|TREE)

# Conwy's four eastern turrets reach above adjoining wall walks.
# Each pair x,y,radius comes from a ring fit to the measured returns.
# Resolve on demand in 'towers' so a new survey can be checked.
CONWY={
 'Prison Tower':(278364.5,377429.5,6.78,39.42),
 'Kitchen Tower':(278360.5,377468.5,6.49,40.57),
 'North-West Tower':(278331.5,377466.,7.12,41.73),
 'South-West Tower':(278336.,377441.,6.53,41.50),
 'Chapel Tower':(278418.,377476.,6.41,39.51),
 "King's Tower":(278423.5,377448.,6.68,39.84),
 'Bakehouse Tower':(278392.5,377440.,5.86,39.37),
 'Stockhouse Tower':(278389.,377472.,6.50,40.)
}
def conwy(m,f,rows):
    footprint=sh.union_all(f.shapes)
    towers=[]
    for title,(x,y,r,h)in CONWY.items():
        c=x,y;sentry=False
        towers.append(ring(c,r-.61))
        if x>278380:
            j,i=f.bounds(ring(c,r+2.2))
            dy,dx=np.nonzero(f.d[j,i]>h+3.4)
            if len(dx):sentry=atan2(np.mean(dy)+f.y+j.start+.5-y,np.mean(dx)+f.x+i.start+.5-x)
        roundel(m,f,c,r,h-.52,NORTH,False,True,True,sentry)
    cut=sh.union_all(towers)
    solids=supported(f,f.shapes,6.35,2.06,sigma=.42)
    gate=Point(278332.2,377453.5)
    for q in solids:
        if q.area<2.4:continue
        for p in parts(q.difference(cut)):
            if p.area<3.86 or not p.intersects(footprint.buffer(4.)):continue
            shell(m,f,p,NORTH,'shell',True,1.58,26.,7.4,clip=(-2.,36.95))
            footprint_mask(m,f,p,1.25)
    return footprint

def deep(m,f,rows,key):
    """Trace surviving structures where a single heritage footprint
    covers many different levels, and interior rooms may be unroofed."""
    col={'r1721074':GRIT,'w70264991':(158,148,126),'w117407449':NORTH,
         'w350627267':(157,141,127),'w138704315':(136,129,112)}.get(key,NORTH)
    ext,low,default,upper,merlons={
       'w117407449':(4.2,1.83,8.3,32.,True),
       'w138704315':(2.,1.04,1.52,8.25,False),
       'w350627267':(3.72,2.,5.6,33.,False),
       'r1420592':(2.,1.22,2.94,24.,False)
    }[key]
    shapes=supported(f,f.shapes,ext,low,sigma=.41)
    mapped=sh.union_all(f.shapes)
    mound=sh.union_all(shapes)
    for p in shapes:
        if p.area<3.43:continue
        a=p.intersection(mapped.buffer(1.9,quad_segs=2)).area/p.area
        if a<.17 and p.area<50.:continue
        if key=='w350627267' and p.area<160 and a<.48:continue
        shell(m,f,p,col,'shell' if merlons else 'ruin',merlons,low,upper,default)
        footprint_mask(m,f,p,1.37)
    if key in ('w138704315','r1420592'):
        for p in parts(mapped.difference(mound.buffer(.22,quad_segs=2))):
            if p.area<5.:continue
            shell(m,f,p,tone(col,.88),'ruin',False,.58,2.37,.99,detail=LOCAL)
            footprint_mask(m,f,p,.92)
    if key=='w350627267':
        for q in rows:
            if q['geometry_role']=='alignment':
                t=q['geometry'].difference(mound.buffer(1.78))
                strip(m,f,t,col,1.56,1.2,9.,4.)
    return mapped

def south(m,f,rows,key):
    for q in rows:
        g=q['geometry'];wall=q['structural_class']=='wall'
        if key=='w29846121' and q['uid']=='w978196089':continue
        if q['geometry_role']=='alignment':
            if key=='w29846121':
                strip(m,f,g,(162,154,135),2.21,2.31,8.9,4.4)
            elif key=='w37621913':strip(m,f,g,ISLE,1.51,1.38,8.93,3.35)
            elif key in ('w29329595','w29333580','r14064571'):
                h=holes(g)
                strip(m,f,g.difference(h),NORTH,1.53,2.6,9.,4.91,True,'walk')
            else:
                strip(m,f,g,(147,122,106),1.61,1.,7.86,float(q['height_m'] or 3.3),False,'military')
            continue
        for p in parts(g):
            if wall:
                shell(m,f,p,ISLE,'ruin',False,1.,12.,2.89)
                footprint_mask(m,f,p)
            elif q['structural_class']=='tower':
                # Portchester's square keep has deep-set pairs of
                # windows, vertical stone pilasters and an open top.
                x,y,a,l,w=footprint(p)
                b=f.floor((x,y))
                gg,d=f.sample(p)
                h=float(np.percentile(d,80)) if len(d)>15 else b+29.6
                clear=p.buffer(-2.65)
                for r in parts(p.difference(clear)):
                    shell(m,f,r,ISLE,'walk',True,4.,34.,28.,h)
                for i in (-1,1):
                    for j in (-1,1):
                        c=(x+.5*(i*(l-1.24)*cos(a)-j*(w-1.21)*sin(a)),y+.5*(i*(l-1.24)*sin(a)+j*(w-1.21)*cos(a)))
                        low_box(m,quad(c,a,2.23,2.51),b-3.,h+.63,tone(ISLE,.92),STONE,lod=FAR)
                m.mask(x,y,a,l,w,b-3.,h+.41,ALL)
            else:building(m,f,p,ISLE if key in ('w29846121','w37621913')else (150,121,100),q['height_m'])
    return sh.union_all(f.shapes)

