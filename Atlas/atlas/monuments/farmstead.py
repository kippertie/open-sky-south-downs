"""Individual farm ranges. Site frames fitted to the surface survey.

Bowcombe Farm, Isle of Wight. Historic England NHLE 1034469 gives the
period, plan, materials, cart bays and vent type. The return wings are
surveyed separately. Contemporary doors, roof repairs, translucent panels
and yard furniture are indicative. All elevations are in m ODN.
"""
from .model import *
from .members import beam
from .rail.structures import oriented,window,pad
from .region import verify
import random

STONE=(163,154,128)
CHALK=(191,185,161)
CANOPY=(142,138,126)
SHEET=(113,118,117)
GREEN=(83,96,86)
PINE=(99,89,74)
DARK=(48,45,40)
STEEL=(116,119,116)
ALLOY=(167,169,163)
GLAZE=(177,184,178)
TARRED=(65,60,54)
RED=(130,84,63)

def range_roof(m,p,l,r,back,crest,front,base,levels,wall,metal,mat=FLINT,
               weather=0,over=.16,lod=LOCAL,gutter=True):
    """p is a right handed frame with the ridge following the first axis.
    Each pitch has its own horizontal run and eaves level. The UV basis
    follows the fall of the roof even on near-flat sheets."""
    low,peak,high=levels
    seed=random.Random(weather)
    x0,x1=l-over,r+over
    def point(a,b,h):return z(p(a,b),h)
    for sign,edge,level in ((-1,back,low),(1,front,high)):
        L,R=(l,r)if sign<0 else (r,l)
        m.wall(p(L,edge),p(R,edge),base,level,wall,mat,lod,4.25)
        v=edge+sign*over
        h=level-over*(peak-level)/abs(crest-edge)
        slope=hypot(peak-h,v-crest)
        count=max(2,round((x1-x0)/2.27)) if weather else 1
        for j in range(count):
            a=x0+(x1-x0)*j/count
            b=x0+(x1-x0)*(j+1)/count
            u=(a-x0)/3.4;t=(b-x0)/3.4;q=slope/3.7
            pts=[point(a,v,h),point(b,v,h),point(b,crest,peak),point(a,crest,peak)]
            tex=[(u,q),(t,q),(t,0),(u,0)]
            tint=tone(metal,.936+.123*seed.random()) if weather else metal
            if sign>0:pts.reverse();tex.reverse()
            m.face(pts,tint,ZINC,lod,uv=tex)
        a,b=(x0,x1)if sign<0 else (x1,x0)
        m.wall(p(a,v),p(b,v),h-.126,h+.028,tone(metal,.78),RENDER,CLOSE)
        if gutter:
            beam(m,point(a,v,h-.023),point(b,v,h-.023),.18,TARRED,.148,CLOSE,RENDER,True,sides=6)
            for x in [l+.3,r-.3]:
                beam(m,point(x,edge+.095*sign,base),point(x,v,h),.13,TARRED,lod=CLOSE,sides=6)
    for sign,x in ((-1,l),(1,r)):
        for a,b,h,i in [(back,crest,low,peak),(crest,front,peak,high)]:
            A,B=(a,b) if sign>0 else (b,a)
            top=(h,i)if sign>0 else(i,h)
            m.wall(p(x,A),p(x,B),base,top,wall,mat,lod,4.25,A)
            xx=x+sign*over
            beam(m,point(xx,a,h),point(xx,b,i),.152,tone(metal,1.09),.187,CLOSE,cap=True)
    beam(m,point(x0,crest,peak),point(x1,crest,peak),.278,tone(metal,1.17),.164,CLOSE,cap=True)
    # Three stepped contact strips retain the lower eaves height. Only the
    # mask suppresses an intersecting generic model, including annexes.
    angle=atan2(p(1,0)[1]-p(0,0)[1],p(1,0)[0]-p(0,0)[0])
    mid=.5*(l+r)
    m.mask(*p(mid,.5*(back+front)),angle,r-l,front-back,base,peak,ROOF|TREE)
    for edge,level in ((back,low),(front,high)):
        for j in range(3):
            t=(j+.5)/3
            m.mask(*p(mid,edge+t*(crest-edge)),angle,r-l,abs(crest-edge)/3,base,
                   level+t*(peak-level),SOLID)
def rooflights(m,p,left,right,v0,v1,h0,h1,n):
    for j in range(n):
        a=left+(right-left)*(j+.46)/n
        A,B=a-.577,a+.577
        def P(x,t):return z(p(x,v0+(v1-v0)*t),h0+(h1-h0)*t+.063)
        coords=[P(A,.27),P(B,.27),P(B,.82),P(A,.82)]
        if v0>v1:coords.reverse()
        m.face(coords,tone(GLAZE,1.-.034*(j%3)),PANES,CLOSE,3.88)
        for a,b in zip(coords,coords[1:]+coords[:1]):
            beam(m,a,b,.06,STEEL,lod=CLOSE)
def vent(m,p,u,v,h,w,sign):
    for d,c in ((.065,CHALK),(.116,DARK)):
        a=w*(.83 if d>.08 else 1.19)
        o=v+sign*d
        m.face([z(p(u+sign*a*.5,o),h-.24*a),z(p(u-sign*a*.5,o),h-.24*a),z(p(u,o),h+.616*a)],c,RENDER,CLOSE)
def barn_door(m,p,u,v,sill,head,width,sign,blocked=False,green=False):
    w=width*.5
    def pt(a,d,h):return z(p(u+a,v+sign*d),h)
    def face(x,y,d,b,t,c,material):
        a,r=(x,y)if sign<0 else (y,x)
        m.wall(p(u+a,v+sign*d),p(u+r,v+sign*d),b,t,c,material,CLOSE,2.83)
    face(-w-.157,w+.157,.053,sill,head+.19,RED if blocked else DARK,BRICK if blocked else RENDER)
    if blocked:
        face(-w,w,.088,sill,head,tone(STONE,.89),FLINT)
    else:
        for a,b in ((-w+.045,-.04),(.04,w-.045)):
            col=tone(GREEN if green else PINE,1 if a<0 else 1.076)
            face(a,b,.09,sill,head,col,BOARDS)
            for f in (.14,.83):
                t=sill+f*(head-sill)
                face(a,b,.146,t,t+.153,tone(col,.765),RENDER)
                x=a if a<0 else b
                face(min(x,x*.56),max(x,x*.56),.178,t+.019,t+.087,DARK,RENDER)
            beam(m,pt(a if a<0 else b,.159,sill+.633),pt(b if a<0 else a,.159,head-.605),
                 .093,tone(col,.762),.153,CLOSE)
    beam(m,pt(-w-.29,.149,head+.122),pt(w+.29,.149,head+.122),.228,TARRED,.243,CLOSE,cap=True)
def bowcombe(m):
    p=oriented((446965.,86622.),-.74629)
    # 50 m masonry core, rear lean-to, and the two cross wings distinguishable
    # in the 1 m paired survey. Their ridges and eaves are at different levels.
    l,r=-18.73,31.06
    v0,v1=-2.21,5.68
    ground=37.09
    range_roof(m,p,l,r,v0,1.82,v1,ground,(42.59,46.78,42.71),STONE,SHEET,weather=1706)
    for s in (-1,1):
        v=v0 if s<0 else v1
        for i in range(12):
            u=l+(r-l)*(i+.5)/12
            if i in (2,5,9):
                barn_door(m,p,u,v,37.6,41.94,3.61,s,s<0 or i==5)
            else:
                for h in (40.2,41.43):vent(m,p,u,v,h,.43,s)
    for x,s in ((l,-1),(r,1)):
        q=lambda u,v:p(x+v,1.82-u)
        for t in range(3):
            for j in range(3-t):
                vent(m,q,(j-(2-t)*.5)*1.24,0,43.04+.84*t,.52,s)
        for offset in [v0+.147,v1-.147]:
            for j in range(9):
                low=38.24+.459*j
                length=.385 if j%2 else .624
                pad(m,p,x-s*(length*.5-.068),offset,length,.384,low,low+.437,CHALK,CHALK,FLINT,FLINT)
    # On the low side of the barn a second, shallower roof faces the yard.
    range_roof(m,p,-18.12,29.96,-12.96,-5.86,-2.27,ground,(41.06,43.84,42.52),
               (116,109,90),CANOPY,BOARDS,weather=709,over=.106)
    rooflights(m,p,-17.7,29,-12.96,-5.86,41.06,43.84,7)
    for i in range(12):
        x=-18.12+(i+.5)*4.006
        if i in [2,3,8,9]:
            barn_door(m,p,x,-12.96,38.04,40.83,3.64,-1,False,True)
        else:
            m.wall(p(x-2.004,-13.017),p(x+2.004,-13.017),37.4,39.78,tone(STONE,.86),FLINT,CLOSE,3.27)
            if i in (0,6,11):
                window(m,p,x,-12.966,2.599,40.015,40.705,PANES,(75,83,85),STEEL,-1)
        beam(m,z(p(x-1.958,-13.099),38.27),z(p(x-1.958,-13.099),40.99),.147,TARRED,lod=CLOSE)
    # The long units face opposite directions across a shared high party wall.
    q=lambda u,v:p(-v,u)
    range_roof(m,q,5.62,41.83,-12.74,-5.32,4.42,ground,(43.92,45.71,43.83),
               (140,140,127),(138,143,136),ZINC,251)
    range_roof(m,q,5.64,41.47,4.45,12.51,19.65,ground,(41.62,43.69,41.89),
               (104,112,101),(126,130,124),ZINC,219)
    rooflights(m,q,6,41,-12.74,-5.32,43.92,45.71,6)
    rooflights(m,q,6,41,4.45,12.51,41.62,43.69,7)
    for j in range(8):
        u=7.922+4.498*j
        for sign,v in ((1,19.65),(-1,-12.74)):
            a,b=u+2.239*sign,u-2.239*sign
            m.wall(q(a,v+sign*.068),q(b,v+sign*.068),ground,39.28 if sign>0 else 40.32,
                   tone(RED,.89)if sign>0 else STONE,BRICK if sign>0 else FLINT,CLOSE)
            beam(m,z(q(a,v+sign*.146),ground),z(q(a,v+sign*.146),41.84 if sign>0 else 43.91),
                 .145,STEEL,.126,CLOSE)
        if j in (1,4,5,7):
            barn_door(m,q,u,19.674,37.51,41.376,3.768,1,green=True)
        else:window(m,q,u,19.67,3.25,40.42,41.17,PANES,(64,81,90),STEEL,1)
        # Group the control doors with shutter openings, without inventing
        # a terrace of cottages or eleven private driveways here.
        if j in (0,3,6):
            window(m,q,u,-12.76,3.571,37.49,42.27,SHUTTER,GREEN,STEEL,-1)
        else:
            window(m,q,u,-12.795,2.61,41.66,42.97,PANES,(84,96,102),ALLOY,-1)
            if j in [1,4,7]:window(m,q,u,-12.791,1.004,37.692,39.972,DOOR,GREEN,STEEL,-1)
    for centre,w,h,v in ((-11.99,14.92,41.55,41.47),(4.02,16.86,43.63,41.83)):
        m.wall(p(centre+w*.5,v+.05),p(centre-w*.5,v+.05),ground,39.622,STONE,FLINT,CLOSE)
        window(m,p,centre-1.02,v+.053,4.56,37.49,h-.146,SHUTTER,GREEN,STEEL,1)
        window(m,p,centre+2.19,v+.063,1.04,37.49,39.8,DOOR,TARRED,ALLOY,1)
        if centre>0:
            for x in (-2.4,1.21,5.,9.27):window(m,p,x,v,2.31,43.16,43.862,PANES,(70,84,91),STEEL,1)

def build():
    m=Model();bowcombe(m)
    dest=SRC/'monuments/farmstead'
    m.save(dest);print(verify(dest/'Index.bin'))
if __name__=='__main__':build()
