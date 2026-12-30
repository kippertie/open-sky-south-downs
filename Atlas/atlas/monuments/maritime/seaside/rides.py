"""Static, independently modelled recreational structures. Plan coordinates
are mapped. Use stepped colours and silhouettes that hold at gliding heights.
No ride logos, character artwork, signs or park-owned 3D meshes are used.
"""
from ...model import *
from ...members import beam
from ...fabric import quad,frustum,low_box
from ..domain import line_parts
from math import pi,ceil
import zlib
from scipy.ndimage import gaussian_filter1d

CREAM=(232,219,184);BONE=(221,219,200);SEA=(50,120,134);NAVY=(50,82,96)
SCARLET=(180,57,46);GOLD=(221,158,53);STEEL=(109,119,118);SHADOW=(57,66,68)
COLOURS=(SCARLET,SEA,GOLD,(105,147,172),(83,131,94),(185,92,59))
def tint(tag):return COLOURS[zlib.crc32(tag.encode())%len(COLOURS)]
def pole(m,c,w,lo,h,col,lod=LOCAL):
    if h>lo+.025:beam(m,z(c,lo),z(c,h),w,col,lod=lod,cap=True)

def wheel(m,g,base,a,large):
    if g.area>4:
        x,y,a,l,w=footprint(g)
        radius=min(29.,max(6.,.46*l))
        depth=min(4.,max(1.55,w*.64))
    else:
        x,y=g.centroid.coords[0];radius=13.5 if large else 4.12
        depth=2.37 if large else 1.26
    h=base+radius+(3.25 if large else 1.86)
    c,s=cos(a),sin(a);n=24 if large else 10
    def p(t,w=0):return x+c*t-s*w,y+s*t+c*w
    def hub(t,r,w):return z(p(r*cos(t),w),h+r*sin(t))
    for sign in (-1,1):
        low=p(-.59*radius,sign*(depth*.53+.91))
        mid=z(p(0,sign*(depth*.5+.55)),h)
        far=p(.59*radius,sign*(depth*.53+.91))
        for point in (low,far):
            beam(m,z(point,base),mid,.41 if large else .18,SEA,lod=FAR,end=.78)
            pole(m,point,.75,base-.08,base+.66,BONE)
        side=sign*.5*depth;dt=tau/n
        for i in range(n):
            t=dt*i
            q=hub(t,radius,side);r=hub(t+dt,radius,side)
            beam(m,q,r,.24 if large else .14,BONE,lod=FAR)
            beam(m,hub(t,radius*.909,side),hub(t+dt,radius*.909,side),.113,GOLD,lod=LOCAL)
            beam(m,hub(t+.13,radius*.105,-side),q,.11 if large else .08,BONE,lod=LOCAL)
            if i%2==0:beam(m,hub(t-.13,radius*.105,-side),r,.086,BONE,lod=LOCAL)
            beam(m,q,hub(t+dt,radius*.909,side),.103,BONE,lod=CLOSE)
            if sign>0:
                beam(m,q,hub(t,radius,-side),.185,SCARLET,lod=LOCAL)
                c0=p(radius*cos(t));floor=q[2]-(2.09 if large else 1.32)
                d=1.69 if large else 1.04
                low_box(m,quad(c0,a,d,d*.91),floor,floor+.75,COLOURS[i%len(COLOURS)],SHADOW,RENDER,TAR,FAR)
                low_box(m,quad(c0,a,d*1.04,d),q[2]-.3,q[2]-.17,BONE,SCARLET,RENDER,ZINC,LOCAL)
                for k in (-1,1):
                    b=p(radius*cos(t),k*d*.38)
                    pole(m,b,.095,floor+.73,q[2]-.14,BONE,CLOSE)
    beam(m,z(p(0,-depth*.5-.91),h),z(p(0,depth*.5+.91),h),radius*.176,SCARLET,lod=FAR,cap=True,sides=10)
    m.mask(x,y,a,2*radius+1.8,depth+1.7,base,h+radius+.35,ALL)

def canopy(m,c,r,a,lo,high,tone1,tone2,n=16,lod=LOCAL):
    for i in range(n):
        def point(j):return c[0]+r*cos(a+tau*j/n),c[1]+r*sin(a+tau*j/n)
        p=point(i);q=point(i+1)
        col=tone1 if i%2 else tone2
        m.face([z(p,lo),z(q,lo),z(c,high)],col,RENDER,lod)
        m.wall(p,q,lo-.35,lo,col,RENDER,LOCAL)

def roundabout(m,c,a,r,base,key,carousel):
    accent=tint(key)
    low=base+.38;top=base+min(5.38,max(3.4,.58*r))
    frustum(m,c,r,base,low,r,accent,CREAM,RENDER,LOCAL,18,a)
    frustum(m,c,.21*r,low,top+.4,.19*r,SCARLET,BONE,RENDER,LOCAL,9,a)
    n=16 if r>5 else 12
    def at(i,d):
        return c[0]+d*cos(a+tau*i/n),c[1]+d*sin(a+tau*i/n)
    if carousel:
        canopy(m,c,r,a,top,top+min(3.9,.38*r),accent,CREAM,n,FAR if r>6.5 else LOCAL)
        pole(m,c,.129,top,top+min(4.8,.44*r),GOLD)
        for i in range(n):
            p=at(i,r*.82)
            pole(m,p,.124,low,top+.21,GOLD)
            low_box(m,quad(p,a+tau*i/n,1.06,1.21),low+.29,low+1.1,COLOURS[i%6],BONE,RENDER,RENDER,CLOSE)
    else:
        for i in range(0,n,2):
            p=at(i,r*.81)
            h=low+1.66+.87*cos(tau*i/n)
            beam(m,z(c,top-.29),z(p,h),.29,accent,lod=LOCAL)
            low_box(m,quad(p,a+tau*i/n,1.59,1.43),h-.65,h+.11,COLOURS[(i//2)%6],SHADOW,RENDER,RENDER,LOCAL)
        canopy(m,c,.35*r,a,top,top+.98,accent,GOLD,10)
    m.mask(*c,a,1.75*r,1.75*r,base,top+(1.5 if carousel else .5),ALL)

def spiral(m,c,a,r,base):
    top=base+2.57*r
    frustum(m,c,r*.73,base,top,r*.48,CREAM,SCARLET,RENDER,FAR,16,a)
    for k in range(4):
        q=(k+.33)*.25;b=base+q*(top-base)
        w=(.74-.25*q)*r
        frustum(m,c,w,b,b+.79,w-.024*r,SCARLET,None,RENDER,LOCAL,16,a)
    canopy(m,c,r*.72,a,top+.53,top+.53+.71*r,SCARLET,CREAM,16,FAR)
    def ramp(i):
        u=i/62.;v=a+tau*2.41*u;radius=r*(.916-.21*u)
        return c[0]+radius*cos(v),c[1]+radius*sin(v),base+.42+(top-base-.52)*u
    for i in range(62):
        beam(m,ramp(i),ramp(i+1),1.02,SCARLET,.31,LOCAL)
        p,q=ramp(i),ramp(i+1)
        beam(m,z(p[:2],p[2]+.18),z(q[:2],q[2]+.18),.72,CREAM,.1,CLOSE)
    m.mask(*c,a,1.79*r,1.79*r,base,top+.6*r,ALL)

def railride(m,line,base,grid,flume,seed):
    # The horizontal alignment comes entirely from the way. Interpolate
    # measured first returns where present. A smooth height profile fills
    # missing sections and keeps a continuous start and finish on loops.
    if line.length<1.:return
    n=max(4,ceil(line.length/1.55))
    stations=np.linspace(0.,line.length,n+1)
    path=sh.get_coordinates(sh.line_interpolate_point(line,stations))
    u=stations/line.length
    level=base+2.17+(4.77 if flume else 7.15)*(.5+.5*np.cos((2+seed%2)*tau*u+seed%3))**2
    if grid is not None:
        x,y,v=grid
        i,j=np.floor((path-[x,y])).astype('i4').T
        valid=(i>=0)&(j>=0)&(i<v.shape[1])&(j<v.shape[0])
        i,j=i.clip(0,v.shape[1]-1),j.clip(0,v.shape[0]-1)
        h=v[j,i]
        good=valid&(h>base+1.03)&(h<base+26.)
        if good.sum()>=n*.24:
            measured=np.interp(u,u[good],h[good])-0.32
            level=.21*level+.79*measured.clip(base+1.58,base+20)
    loop=lens(path[0],path[-1])<.92
    if loop:level[0]=level[-1]=.5*(level[0]+level[-1])
    h=gaussian_filter1d(level,1.73,mode='wrap'if loop else'nearest')
    if loop:h[-1]=h[0]
    col=(53,117,149)if flume else(183,55,41)
    recent=None
    for j,(p,q)in enumerate(zip(path,path[1:])):
        if lens(p,q)<.21:continue
        at,d=frame(p,q)
        beam(m,z(p,h[j]),z(q,h[j+1]),1.35 if flume else 1.16,col,.264,LOCAL)
        for sign in (-1,1):
            dy=sign*(.81 if flume else .52)
            beam(m,z(at(0,dy),h[j]+.153),z(at(d,dy),h[j+1]+.153),.19,BONE,.38 if flume else .168,CLOSE)
        if j%4==0:
            pole(m,p,.27,base,h[j],STEEL)
            if recent is not None:beam(m,z(recent,base+.18),z(p,h[j]-.15),.143,NAVY,lod=LOCAL)
            recent=p
        m.segment(p,q,1.42,h[j]-.38,h[j]+.41,ALL)

def rides(m,site,base,grid,a):
    keep=[];count=0
    for item in site:
        key=item['uid'];g=item['geometry'];kind=item['kind']
        if kind in ('rail','walk','road','building','shelter'):continue
        c=g.centroid.coords[0]
        if kind in ('big_wheel','small_wheel'):
            wheel(m,g,base,a,kind=='big_wheel');keep.append(g.buffer(2))
        elif kind=='roller_coaster'and g.length>4:
            for line in line_parts(g):railride(m,line,base,grid,'roller_coaster'in item['tags'],zlib.crc32(key.encode()))
            keep.append(g.buffer(1.8))
        elif kind=='helter_skelter':
            spiral(m,c,a,4.,base);keep.append(g)
        elif kind in ('carousel','amusement_ride')and 12<g.area<390:
            r=sqrt(g.area/pi)
            roundabout(m,c,a,r,base,key,kind=='carousel')
            keep.append(g)
        elif kind=='log_flume':
            m.plate(g,base+.094,(93,137,142),ZINC,LOCAL)
            keep.append(g)
        elif kind in ('trampoline','bumper_car')and g.area>20.:
            m.block(g,base,base+.3,tint(key),SHADOW,RENDER,TAR,LOCAL)
            if kind=='bumper_car':
                m.block(g,base+3.63,base+4.28,SCARLET,(125,141,147),RENDER,ZINC,LOCAL)
                for q in sh.get_coordinates(g.minimum_rotated_rectangle)[:4]:
                    pole(m,q,.21,base,base+3.78,CREAM)
            keep.append(g)
        else:continue
        count+=1
    return sh.union_all(keep) if keep else sh.Polygon(),count
