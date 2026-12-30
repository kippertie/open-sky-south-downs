"""Short-range station surfaces, coping stones and lineside furniture."""
from ..model import *
from ..members import beam
from ..fabric import frustum,low_box,quad
from .survey import Deck,Roof
from math import ceil
import zlib
STONE=(173,168,151); PALE=(220,213,186); STEEL=(82,89,88)
GREEN=(41,74,59); MAROON=(109,52,42);BLUE=(54,76,97);CREAM=(210,199,167)
LEAD=(87,90,91); YELLOW=(228,201,99); WHITE=(230,224,207)
BRICKWORK=(126,83,65); BOARD=(184,164,122)
def key(f):return zlib.crc32(f.uid.encode())
def primary(f):
    return (GREEN,MAROON,GREEN,BLUE)[key(f)%4]
def edge(m,p,a,b,w,d,h,k,c,lod,material=RENDER):
    m.face([z(p(a,w),h),z(p(b,w),k),z(p(b,d),k),z(p(a,d),h)],c,material,lod)
def topbar(m,a,b,w,h,k,c,lod=CLOSE):
    p,l=frame(a,b)
    edge(m,p,0,l,-w*.5,w*.5,h,k,c,lod)

def ramp(m,deck,occupied,near,stats):
    f=deck.feature
    seed=key(f)
    heritage=deck.heritage
    surface=f.tags.get('surface','')
    slabs=surface in ('paving_stones','concrete:plates','sett')
    slate=(145,139,126) if heritage or slabs else (109,108,103)
    colour=tone(slate,.93+.017*(seed%9))
    frame_colour=primary(f)
    poly=deck.poly
    # Use the same sampled vertices in the top and all the kerb faces.
    for triangle in tri(poly):
        pts=[z(p,deck.xyz[p]) for p in triangle]
        # Contour may contain intermediate platform measurements. No
        # locally generated planar hull across a bend or a track opening.
        m.face(pts,colour,RENDER,LOCAL,9.)
    base=min(deck.z)-.23
    lx,ly,theta,l,w=footprint(poly)
    if (l*w)<1.34*poly.area:
        m.mask(lx,ly,theta,l,w,float(min(deck.ground))-.18,float(max(deck.z))+.055,TREE|SOLID)
    else:
        # A long curved platform can wrap around a wholly separate plot.
        # A centreline-aligned rectangle would erase neighbouring trees.
        for a,b,h,k in zip(deck.xy,deck.xy[1:],deck.z,deck.z[1:]):
            if not .18<lens(a,b)<7.5:continue
            p,span=frame(a,b)
            if not poly.covers(sh.Point(p(span*.5,.81))):continue
            m.segment(p(0,1.),p(span,1.),2.1,min(h,k)-1.15,max(h,k)+.047,TREE|SOLID)
    offset=0
    lighting=not f.tags.get('lit')=='no'
    gap=22.+seed%7
    mark=8.+(seed%17)*.56
    style=(seed>>4)%6
    if poly.area/len(deck.xy)>1.7:sh.prepare(poly)
    for ring in (poly.exterior,*poly.interiors):
        coords=list(ring.coords)
        n=len(coords)
        accumulator=0.;last=-30.
        for j,(a,b) in enumerate(zip(coords,coords[1:])):
            i=offset+j
            l=lens(a,b)
            if l<.046:continue
            p,span=frame(a,b)
            h,k=deck.z[i:i+2]
            low=min(h,deck.ground[i])-.44;end=min(k,deck.ground[i+1])-.44
            brick=BRICKWORK if heritage else (127,120,105)
            m.wall(a,b,(low,end),(h,k),brick,BRICK if heritage else RENDER,LOCAL,4.,accumulator)
            accumulator+=l
            if l<.23:continue
            d1,d2=deck.distance[i:i+2]
            # A yellow line on an outer wall or platform end would create
            # an implausible coloured border around the entire station.
            across=p(span*.5,-.42)
            if not (.81<min(d1,d2) and max(d1,d2)<(2.49 if deck.narrow else 3.34)
                and abs(d1-d2)<span*.48+.21):continue
            foot=between(deck.foot[i],deck.foot[i+1],.5)
            if lens(across,foot)>min(2.97,(d1+d2)*.5-.11):continue
            m.wall(a,b,(h-.159,k-.159),(h+.031,k+.031),STONE,RENDER,CLOSE)
            edge(m,p,0,l,.0,.411,h+.032,k+.032,STONE,LOCAL)
            edge(m,p,0,l,.052,.167,h+.055,k+.055,WHITE,CLOSE)
            if not heritage and not deck.narrow:
                # Dark tactile band and warning line retained only on
                # boarding edges with sufficient depth behind them.
                if poly.contains(sh.Point(p(span*.5,1.14))):
                    edge(m,p,0,l,.57,.876,h+.029,k+.029,(148,136,109),CLOSE)
                    edge(m,p,0,l,1.027,1.124,h+.042,k+.042,YELLOW,CLOSE)
            stats['boarding_metres']+=int(round(l))
            if not lighting or accumulator-last<gap or accumulator<mark or span<1.5:continue
            shift=min(3.08,1.87+.21*(seed%5))
            point=p(.5*l,shift)
            if not poly.contains(sh.Point(p(.5*l,shift+.46))):continue
            if len(occupied.query(sh.Point(point),predicate='dwithin',distance=1.18)):continue
            # Do not repeat equipment on the other side of an island.
            if any(lens(point,b0)<13.5 for b0 in near):continue
            near.append(point)
            last=accumulator
            z0=.5*(h+k)
            s=4.07 if heritage else 5.65
            steel=frame_colour if heritage else (102,110,114)
            frustum(m,point,.123,z0-1.4,z0+s,.069,steel,None,RENDER,CLOSE,5)
            if heritage:
                frustum(m,point,.123,z0+s-.27,z0+s+.21,.28,CREAM,PALE,PANES,CLOSE,4)
                frustum(m,point,.319,z0+s+.205,z0+s+.521,.044,frame_colour,STEEL,RENDER,CLOSE,4)
            else:
                beam(m,z(p(.5*l,shift+.12),z0+s),z(p(.5*l,shift-.84),z0+s),.216,STEEL,.19,CLOSE)
            if ((j+style)%4)==1:
                # Blank double-sided station nameboard. No service brands.
                t0=p(.5*l-1.24,shift);t1=p(.5*l+1.24,shift)
                m.wall(t0,t1,z0+1.95,z0+2.52,frame_colour,RENDER,CLOSE)
                m.wall(t1,t0,z0+1.95,z0+2.52,frame_colour,RENDER,CLOSE)
                m.wall(p(.5*l-1.146,shift-.044),p(.5*l+1.146,shift-.044),z0+2.04,z0+2.43,PALE,RENDER,CLOSE)
                stats['signboards']+=1
            stats['lights']+=1
        offset+=n
    stats['platforms']+=1
    stats['heritage_platforms']+=int(heritage)
    stats['platform_area']+=int(round(poly.area))

def circle_out(m,v,stats):
    x,y,t,l,w=v.shape
    if l>1.5*w or min(l,w)<4:return
    r=min(l,w)*.5;c=x,y;h=max(v.hi-.32,v.floor+.22)
    frustum(m,c,r+.17,v.lo-.42,h,r+.17,STONE,(91,88,81),RENDER,LOCAL,24)
    frustum(m,c,r-.48,h,h+.052,r-.48,STEEL,(66,64,62),RENDER,CLOSE,24)
    # Follow one of the actual tracks that feeds into the turntable.
    paths=list(sh.get_parts(v.track))
    if paths:
        line=min(paths,key=lambda g:sh.distance(g,sh.Point(c)))
        a,b=sh.get_coordinates(line)[[0,-1]]
        if lens(a,b)>1.:t=atan2(b[1]-a[1],b[0]-a[0])
    x0=quad(c,t,2.*r-.38,2.56)
    low_box(m,x0,h+.05,h+.36,STEEL,(133,121,95),RENDER,BOARDS,LOCAL)
    p,n=frame(x0[0],x0[1])
    for d in (.56,2.):
        beam(m,z(p(0,d),h+.414),z(p(n,d),h+.414),.097,LEAD,.11,CLOSE)
    m.mask(x,y,t,2*r,2*r,v.lo-.57,h+.5,TREE|SOLID|ROOF)
    stats['turntables']+=1

