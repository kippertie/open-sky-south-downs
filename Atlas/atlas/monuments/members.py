"""Small structural members in world coordinates. Units are metres."""
from .model import *

def beam(m,p,q,w,rgb,d=None,lod=LOCAL,tile=RENDER,cap=False,end=1.,sides=4):
    # Section follows the local vertical for a sloping member. w and d are
    # full breadth and depth. A circular section uses an inscribed polygon.
    x,y,h=q[0]-p[0],q[1]-p[1],q[2]-p[2]
    run=hypot(x,y);length=hypot(run,h)
    if length<.035 or w<.024:return
    u,v=(x/run,y/run) if run>.00001 else (1.,0.)
    s=h/length;c=run/length
    a=w*.5;b=(d or w)*.5
    if sides==4:
        pairs=[(a,b),(-a,b),(-a,-b),(a,-b)]
    else:pairs=[(a*cos(i*tau/sides),b*sin(i*tau/sides))for i in range(sides)]
    def plane(o,mag):
        X,Y,H=o
        return [(X-mag*(v*y+s*u*z),Y+mag*(u*y-s*v*z),H+mag*c*z)for y,z in pairs]
    P=plane(p,1.);Q=plane(q,end)
    for i in range(sides):
        k=(i+1)%sides
        m.face([P[i],P[k],Q[k],Q[i]],rgb,tile,lod)
    if cap:
        m.face(P[::-1],rgb,tile,lod)
        m.face(Q,rgb,tile,lod)

def polar(c,angle,r):
    return c[0]+cos(angle)*r,c[1]+sin(angle)*r
def circle(c,r,sides=12,angle=0.):
    return [polar(c,angle+tau*i/sides,r)for i in range(sides)]
def rail(m,c,r,bottom,h,col,sides=12,angle=0,lod=CLOSE,d=.075,levels=(.5,1.)):
    pts=circle(c,r,sides,angle)
    for p,q in zip(pts,pts[1:]+pts[:1]):
        beam(m,z(p,bottom),z(p,bottom+h),d,col,lod=lod)
        for u in levels:
            t=bottom+h*u
            beam(m,z(p,t),z(q,t),d,col,lod=lod)
def band(m,c,r,base,height,rgb,lod,sides=12,angle=0,tile=RENDER):
    pts=circle(c,r,sides,angle)
    for p,q in zip(pts,pts[1:]+pts[:1]):
        m.wall(p,q,base,base+height,rgb,tile,lod,ao=False)
