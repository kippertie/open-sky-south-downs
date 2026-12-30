"""Keeper's quarters and other modest attached wings at scenic landmarks.

Their footprints and principal levels use OS/OSM geometry and UKCEH
surface returns. Interiors, openings, roof finishes and masonry details
are a visual interpretation. Dimensions in metres.
"""
from .fabric import *
from .members import beam,polar
MILK=(224,221,207);PAINTED=(214,214,204);GRAPHITE=(83,87,91)
def hipped(m,c,a,l,w,lo,base,eave,top,wall=MILK,cap=GRAPHITE,hip=1.,stacks=0,doors=(),bays=0,tile=RENDER,lid=SLATE,storeys=1,lod=LOCAL):
    # South and north slopes with a ridge shortened by the end hips.
    u,v=cos(a),sin(a)
    def xy(x,y=0.):return (c[0]+u*x-v*y,c[1]+v*x+u*y)
    e=eave+base;z1=top+base
    P=quad(c,a,l,w)
    low_box(m,P,lo,e,wall,None,tile,lid,lod)
    m.mask(*c,a,l,w,lo,e,ALL)
    m.mask(*c,a,l-.36,.52*w,e-.12,z1,SOLID)
    if top>eave+.05:
        eaves=quad(c,a,l+.42,w+.42)
        g=max(.02,l*.5-hip*w*.5)
        p,q=xy(-g),xy(g)
        for i in (0,2):
            L,R=(p,q)if not i else(q,p)
            s,t=eaves[i],eaves[i+1]
            m.face([z(s,e),z(t,e),z(R,z1),z(L,z1)],cap,lid,lod,4.5)
            if hip<.01:
                u1,v1=P[(i+1)%4],P[(i+2)%4]
                m.face([z(u1,e),z(v1,e),z(R,z1)],wall,tile,lod)
            else:m.face([z(t,e),z(eaves[(i+2)%4],e),z(R,z1)],cap,lid,lod)
        beam(m,z(p,z1),z(q,z1),.16,tone(cap,1.19),.14,CLOSE,lid,True)
    else:
        m.face([z(q,z1)for q in P],cap,lid,lod)
    for i,(s,t) in enumerate(zip(P,P[1:]+P[:1])):
        f,L=frame(s,t)
        m.wall(f(0,-.08),f(L,-.08),base-.12,base+.32,tone(wall,.63),FLINT,CLOSE,ao=False)
        m.wall(f(-.15,-.195),f(L+.15,-.195),e-.13,e+.036,tone(wall,.82),ZINC,LOCAL,ao=False)
        beam(m,z(f(.14,-.14),base+.16),z(f(.14,-.14),e),.102,LEAD,lod=CLOSE)
        if L>=4.:
            n=bays if bays and not i%2 else max(1,round(L/3.06))
            for j in range(n):
                x=(j+.5)*L/n
                for k in range(storeys):
                    entrance=(i,j)in doors and k==0
                    width=min(1.6 if not entrance else 1.17,.53*L/n)
                    b=base+eave*k/storeys
                    h=min(2.48,eave/storeys*.78)
                    low=.13 if entrance else max(.5,h-1.58)
                    p0,p1=x-.5*width,x+.5*width
                    m.pane(f(p0,-.084),f(p1,-.084),b+low,b+h,
                           ((129,163,151) if entrance else (176,185,184)),DOOR if entrance else SASH,LOCAL)
                    if entrance:
                        m.wall(f(p0-.1,-.39),f(p1+.1,-.39),b-.55,b+.13,STONE,FLINT,CLOSE,ao=False)
                        m.face([z(f(p0-.1,-.39),b+.13),z(f(p1+.1,-.39),b+.13),z(f(p1+.1),b+.13),z(f(p0-.1),b+.13)],ASHLAR,FLINT,CLOSE)
                    for y in (low,h):
                        beam(m,z(f(p0-.16,-.13),b+y),z(f(p1+.16,-.13),b+y),.12,tone(wall,1.07),.18,CLOSE,FLINT,True)
                    for x1 in (p0-.064,p1+.064):
                        m.wall(f(x1-.074,-.118),f(x1+.074,-.118),b+low,b+h,tone(wall,1.04),FLINT,CLOSE,ao=False)
    for j in range(stacks):
        q=xy((j-(stacks-1)*.5)*l/max(stacks+.55,1.))
        low_box(m,quad(q,a,1.41,.72),e-.1,z1+1.22,wall,wall,tile,FLINT,LOCAL)
        low_box(m,quad(q,a,1.63,.94),z1+1.18,z1+1.42,tone(wall,.94),LEAD,FLINT,SLATE,LOCAL)
        for k in (-1,1):
            frustum(m,polar(q,a,k*.39),.147,z1+1.4,z1+1.76,.139,(142,94,70),DARK,CLAY,CLOSE,7)
    return xy

def catherine(m):
    # Roof median ~4 m. The nearest narrow high returns belong to the
    # octagonal shaft immediately to the south, not to the whole range.
    x,y=449816,75333;b=22.84
    g=lambda u,v:(x+u,y+v)
    hipped(m,g(.86,6.67),-.302,11.08,7.31,b-1.51,b,3.41,4.23,hip=.4,doors=((0,2),),bays=4)
    hipped(m,g(-9.31,8.01),2.12,9.24,4.71,b-1.45,b,3.46,4.33,hip=.25,doors=((2,0),))
    t=g(7.87,8.80)
    frustum(m,t,2.95,b-1.5,b+4.48,2.95,MILK,LEAD,RENDER,LOCAL,12)
    frustum(m,t,3.09,b+4.44,b+5.57,.38,GRAPHITE,LEAD,ZINC,LOCAL,12)
    m.mask(*t,0,5.6,5.6,b-1.3,b+5.51,ALL)
    for j in (0,1,2,3,9,10,11):
        f=(j+.5)*tau/12
        p=polar(t,f,2.94)
        m.pane(polar(p,f-pi/2,.45),polar(p,f+pi/2,.45),b+1.43,b+3.33,WHITE,SASH,CLOSE)
    # Keepers' dwellings with the two rear returns.
    hipped(m,g(50.7,44.48),.11,29.85,9.47,21.86,23.65,3.56,5.72,
           hip=.7,stacks=3,doors=((0,1),(0,4),(0,7)),bays=9)
    for dx,dy in ((36.83,53.11),(62.52,55.86)):
        hipped(m,g(dx,dy),1.681,9.93,4.31,21.95,23.68,3.36,4.41,hip=.25)
    hipped(m,g(24.83,48.32),.067,11.01,6.31,21.9,23.61,3.33,3.81,hip=.22)

def anvil(m):
    x,y=402930,76909;b=41.55;a=.405
    g=lambda u,v:(x+u,y+v)
    xy=hipped(m,g(-5.61,12.43),a,32.8,10.92,b-2.85,b,3.49,6.23,
              hip=1.,stacks=4,doors=((0,1),(0,8),(2,5)),bays=10)
    hipped(m,xy(.06,.21),a+pi*.5,11.55,5.92,b-1.97,b,3.81,6.51,hip=0.)
    hipped(m,g(-3.22,5.25),a+pi*.5,4.81,4.86,b-1.97,b,3.06,3.82,hip=.45)
    for u,v,theta,l,w,base in ((.29,54.24,.406,10.5,6.85,44.59),(-21.,47.18,.46,9.82,5.34,45.17),(-42.55,36.72,-1.16,8.,6.76,45.0)):
        hipped(m,g(u,v),theta,l,w,base-1.91,base,3.22,4.78,hip=0.,doors=((0,0),))

def portland(m):
    x,y=367737,68358;b=10.19;a=1.544
    g=lambda u,v:(x+u,y+v)
    hipped(m,g(.21,19.23),a,17.92,11.57,8.51,b,6.98,7.14,cap=LEAD,hip=1.,storeys=2,bays=5,doors=((0,2),(2,0)))
    for dy,w in ((7.93,3.44),(30.64,8.25)):
        hipped(m,g(.14,dy),a,5.2,w,8.36,b,3.43,3.88,cap=LEAD,hip=.38)
    hipped(m,g(-9.75,-4.85),-.017,10.03,2.87,8.08,b,2.92,3.12,cap=LEAD,doors=((2,0),))
    hipped(m,g(15.12,-2.37),1.574,9.47,5.99,8.15,9.74,3.15,3.33,cap=LEAD,doors=((2,1),))
    hipped(m,g(-9.84,39.53),1.58,13.18,7.1,9.03,10.89,5.68,8.73,hip=0.,stacks=2,storeys=2,doors=((2,1),))
quarters={'w1115212248':catherine,'w272154160':anvil,'w673283498':portland}
