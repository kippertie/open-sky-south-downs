"""Recover masonry plans for unroofed castles from measured structure.

A 1 m survey does not resolve openings and coping stones. These details use
period-appropriate visual proxies. The plan and top profile take precedence
over the idealised repeated bays, including gaps at demolished walls. Avoid
interpreting heavily wooded enclosures, glacis or monument boundaries as
walls or buildings.
"""
import cv2
import numpy as np
import rasterio as rio
from math import ceil
from shapely.affinity import translate
from .relief import Field
from ..fabric import *
from ..members import beam

def parts(g):
    for p in polygons(sh.make_valid(g)):
        if not p.is_empty and p.area>1.4:yield sh.orient_polygons(p)

def polygonise(labels,x,y,sigma=.56,minimum=3):
    """Sub-pixel plan traces with courtyard and well holes retained."""
    ratio=4;size=labels.shape[0]*ratio
    grey=cv2.resize(labels.astype('u1')*255,(size,size),interpolation=cv2.INTER_LINEAR)
    grey=cv2.GaussianBlur(grey,(0,0),sigma*ratio)
    c,h=cv2.findContours((grey>93).astype('u1'),cv2.RETR_CCOMP,cv2.CHAIN_APPROX_SIMPLE)
    def ring(i):
        p=c[i].reshape((-1,2))+.5
        return p/ratio+np.asarray([x,y])
    if h is None:return []
    shapes=[]
    for i,(next_,prev_,child,parent) in enumerate(h[0]):
        if parent>=0 or cv2.contourArea(c[i])<minimum*ratio*ratio:continue
        holes=[]
        while child>=0:
            if cv2.contourArea(c[child])>ratio*ratio*1.6:holes.append(ring(child))
            child=h[0,child,0]
        p=sh.Polygon(ring(i),holes)
        for q in parts(p):
            shapes.extend(parts(q.simplify(.34,preserve_topology=True)))
    return shapes

def supported(f,shapes,extra,low,hold=False,sigma=.54):
    # Limit survey returns to the immediate vicinity of mapped fabric.
    ok=f.valid&(f.h>low)
    X=np.arange(f.n)+.5+f.x
    Y=np.arange(f.n)+.5+f.y
    m=sh.union_all(sh.buffer(shapes,extra,quad_segs=2))
    sh.prepare(m)
    ok&=sh.contains_xy(m,X[None,:],Y[:,None])
    if hold:ok&=(cv2.dilate(f.h,None)-cv2.erode(f.h,None)<23.)
    z=cv2.boxFilter(ok.astype('u1'),-1,(3,3),normalize=False)
    ok&=(z>=3)
    return polygonise(ok,f.x,f.y,sigma=sigma)

def stable(a,b):
    return ((int((a[0]-60000)*16)*362437+int((a[1]+4200)*16)*23339+int(b*14)*1021)&65535)/65536.
def band(m,a,b,lo,hi,wide,col,slab,lod=LOCAL,tile=FLINT):
    pt,l=frame(a,b)
    A,B,C,D=pt(0),pt(l),pt(l,wide),pt(0,wide)
    h0,h1=lo;z0,z1=hi
    m.wall(A,B,lo,hi,col,tile,lod,ao=False)
    m.wall(C,D,(h1,h0),(z1,z0),tone(col,.94),tile,lod,ao=False)
    m.face([z(A,z0),z(B,z1),z(C,z1),z(D,z0)],slab,tile,lod)
    if wide>.27:
        m.wall(B,C,h1,z1,col,tile,lod,ao=False)
        m.wall(D,A,h0,z0,col,tile,lod,ao=False)

def aperture(m,pt,d,b,w,h,col,arched=False,tall=False,metal=False):
    # Recess with splayed jambs and a stone surround standing proud.
    # A reveal is especially important in oblique light at ridge height.
    u=d-w/2;v=d+w/2
    L=pt(u,-.045);R=pt(v,-.045)
    side=.19 if tall else .1
    h1=b+h
    stone=tone(col,1.13 if not metal else .86)
    m.wall(L,R,b,h1,(43,42,39) if not metal else (48,47,42),RENDER,LOCAL,ao=False)
    for d1,s in [(u,-1),(v,1)]:
        m.wall(pt(d1,-.046),pt(d1+s*side,-.16),b-.08,h1,stone,FLINT,CLOSE,ao=False)
        m.wall(pt(d1+s*side,-.16),pt(d1+s*(side+.07),.03),b-.08,h1,tone(stone,.85),FLINT,CLOSE,ao=False)
    band(m,pt(u-side,-.15),pt(v+side,-.15),(b-.14,)*2,(b+.01,)*2,.21,stone,stone,CLOSE)
    if arched:
        top=min(.45*h,.76*w);q=z(pt(u,-.06),h1)
        for j in range(1,7):
            e=pi*(1.-j/6.);r=z(pt(d+.5*w*cos(e),-.06),h1+top*sin(e))
            m.face([q,r,z(pt(d,-.06),h1-.012)],(42,41,39),RENDER,LOCAL)
            beam(m,q,r,side*1.38,stone,.15,CLOSE,FLINT)
            q=r
    else:
        band(m,pt(u-side,-.16),pt(v+side,-.16),(h1,)*2,(h1+.2,)*2,.21,stone,stone,CLOSE)
    if metal:
        m.wall(pt(u+.12,-.067),pt(v-.12,-.067),b+.07,h1-.1,(64,66,62),BOARDS,CLOSE,ao=False)
    elif tall:
        m.wall(pt(d-.062,-.095),pt(d+.062,-.095),b,h1,tone(col,.83),FLINT,CLOSE,ao=False)

def facade(m,a,b,ground,top,col,tag='ruin',start=0.,merlons=False,first=True):
    """Dress a real wall edge. Never align a chimney or walkway across a gap."""
    sea=tag=='casemate';rim=tag in ('walk','shell','ruin')
    pt,L=frame(a,b)
    rise=min(top)-ground
    if rise<1.6:return
    mean=sum(top)/2
    def at(t):return top[0]+(top[1]-top[0])*t/L
    # Keep the silhouette irregular on ruined buildings. A few isolated
    # capstones, and more regular surviving military parapets.
    spacing=2.45 if merlons else 2.94 if rim else 3.21
    step=(.8-start)%spacing if rim else .1
    if rim and rise>3.:
        for t in np.arange(step,L-.26,spacing):
            rnd=stable(a,t+.1)
            if not merlons and rnd<.66:continue
            w=1.21 if merlons else .38+rnd;u=max(.014,t-.56*w);v=min(L-.014,t+.44*w)
            if v-u<.4:continue
            zp=at(u);zq=at(v)
            if abs(zp-zq)>.77: continue
            top1=max(zp,zq)+(.89+rnd*.18 if merlons else .13+rnd*.45)
            band(m,pt(u,.05),pt(v,.05),(zp-.27,zq-.27),(top1,top1-.015),.63,tone(col,.94+rnd*.13),tone(col,1.11))
    if L>1.25 and rise>2 and abs(top[0]-top[1])<1.9:
        if sea or merlons or tag=='military':
            band(m,pt(0,-.06),pt(L,-.06),(top[0]-.29,top[1]-.29),(top[0]+.06,top[1]+.06),.22,tone(col,.88),tone(col,1.18))
    if not first:return
    space=8.3 if sea else 4.7 if rim else 3.64
    step=(.64*space-start)%space
    if not rim and L>=space*1.22:step=(L-(round(L/space)-1)*space)*.5
    for t in np.arange(step,L-.13,space):
        if t<.13 or min(L-t,t)<(.98 if sea else .31):continue
        rnd=stable(a,t+.51)
        if rise<3.8:continue
        if sea and rise>=4.:
            upper=at(t)-1.38
            aperture(m,pt,t,upper-1.43,1.86,1.43,col,False,False,True)
        elif not rim:
            for i in range(max(1,min(4,int((rise-.86)/3.36)))):
                y=at(t)-2.45-i*3.36
                if y<ground+.25 or min(L-t,t)<.58:continue
                aperture(m,pt,t,y,.91,1.26,col,False,True)
        elif rise>=5.7:
            for i in range(max(1,min(4,int((rise-.97)/5.41)))):
                y=at(t)-min(rise*.59,3.9)-i*4.65
                if y<ground+.72 or stable(a,t+i*1.67)<.14:continue
                large=rnd>.76 and min(L-t,t)>.72
                aperture(m,pt,t,y,1.08 if large else .29,1.69 if large else 1.13,col,large,large)

