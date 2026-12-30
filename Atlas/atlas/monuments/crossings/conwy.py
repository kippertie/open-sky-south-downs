"""Three distinct crossings at the foot of Conwy Castle.
Profiles from transverse 1 m Welsh survey samples. Span types and
construction references are listed in towns/bridge_facts.md.
"""
from .arches import *
STONEWORK=(161,150,129)
IRON_TUBE=(96,107,108)
def turret(m,b,d,r,base,h):
    c=b.xy(d,r)
    frustum(m,c,2.36,base,10.4,2.04,tone(STONEWORK,.87),STONE,FLINT,FAR,16)
    frustum(m,c,1.95,10.34,h,1.81,STONEWORK,STONE,FLINT,FAR,16)
    frustum(m,c,2.01,h-.8,h+.05,2.07,tone(STONEWORK,1.13),STONE,FLINT,LOCAL,16)
    m.mask(*c,0,4.18,4.18,base,h+.98,ALL)
    for t in range(10):
        a=t*tau/10
        p=c[0]+1.81*cos(a),c[1]+1.81*sin(a)
        low_box(m,quad(p,a,.48,.59),h,h+.73,STONEWORK,STONE,lod=LOCAL)
def chains(m,b):
    b.deck=.84
    deck(m,b,(134,136,125),mode=1)
    for i in [0.,b.L]:
        b.slab(m,i,12.7,6.01,-3.2,8.81,STONEWORK,STONE,FAR,tile=FLINT)
        b.slab(m,i,7.68,2.97,15.46,18.27,STONEWORK,STONE,FAR,tile=FLINT)
        archway(m,b,i,0.,3.88,13.63,15.67,STONEWORK,2.96,1)
        for j in (-1,1):
            turret(m,b,i,j*3.84,-3.,21.65)
            target=i+(31.3 if i else -24.1)
            fall=b.at(target,j*3.50,10.61 if i else 13.74)
            for h in (20.07,19.31):
                beam(m,b.at(i,j*3.51,h),fall,.23,CHAIN,lod=FAR)
    for j in (-1,1):
        end=None
        for i in range(41):
            v=i/40
            s=b.L*v
            h=19.68-6.47*4*v*(1.-v)
            q=b.at(s,j*3.46,h)
            if end is not None:
                for drop in (0.,.72):
                    beam(m,(end[0],end[1],end[2]-drop),(q[0],q[1],q[2]-drop),.24,CHAIN,.29,FAR)
                beam(m,q,b.pt(s,j*3.20),.125,CHAIN,lod=LOCAL)
            end=q
    lattice(m,b,0.,b.L,-3.13,3.13,-1.14,.08,CHAIN,3.26,LOCAL,gauge=.16,both=False)
def tubular(m,b):
    b.deck=1.24
    deck(m,b,IRON_TUBE,mode=2,paint=False)
    for s in (0.,b.L):
        b.slab(m,s,19.88,9.1,-4.,9.33,STONEWORK,STONE,FAR,tile=FLINT)
        for k in (-1,1):
            b.slab(m,s,3.06,8.36,8.6,26.28,STONEWORK,STONE,FAR,7.32*k,FLINT)
            b.slab(m,s,3.78,8.83,25.36,26.08,STONE,STONE,FAR,7.32*k,FLINT)
            turret(m,b,s,7.87*k,8.81,28.56)
        b.slab(m,s,14.51,8.4,17.45,25.99,STONEWORK,STONE,FAR,tile=FLINT)
        for i in range(-3,4):
            b.slab(m,s,1.1,8.46,25.98,26.94,STONEWORK,STONE,LOCAL,1.92*i,FLINT)
        m.mask(*b.xy(s),b.bearing(s),13.,22.,-3.,30.,TREE|ROOF)
    # Twin wrought-iron tubes. Both railway tracks are inside. Keep
    # the divider and the open mouths at both masonry portals.
    s=np.linspace(0,b.L,19)
    def crown(d):
        return 16.48+3.31*(d/b.L)*(1.-d/b.L)
    for u,v in zip(s,s[1:]):
        for side in (-1,1):
            a,c=.29*side,5.72*side
            m.face([b.at(u,a,crown(u)),b.at(v,a,crown(v)),b.at(v,c,crown(v)),b.at(u,c,crown(u))][::side],
                tone(IRON_TUBE,1.12),ZINC,FAR)
            for q in (a,c):
                m.wall(b.xy(u,q),b.xy(v,q),9.18,(crown(u),crown(v)),IRON_TUBE,ZINC,FAR,6.2,u)
            for q in (u,u+.5*(v-u)):
                beam(m,b.at(q,c+side*.052,9.36),b.at(q,c+side*.052,crown(q)),.15,(83,91,89),lod=LOCAL)
            beam(m,b.at(u,c,crown(u)),b.at(v,c,crown(v)),.24,(103,107,99),lod=FAR)
        m.segment(b.xy(u),b.xy(v),11.7,9.43,max(crown(u),crown(v)),SOLID|TREE)
    for s in (16.6,b.L-16.6):
        piers(m,b,s,CONCRETE,wide=True,thick=2.97)
def roadway(m,b):
    b.deck=.92
    deck(m,b,CONCRETE,lanes=2)
    for side in (-1,1):
        arch_rib(m,b,2.2,b.L-2.2,side*4.5,3.1,12.02,1.24,(143,154,148),panel=5.03)
        for s in np.linspace(4.,b.L-4.,15):
            t=(s-2.2)/(b.L-4.4)
            q=3.1+8.92*4.*t*(1.-t)
            beam(m,b.at(s,side*4.5,q),b.pt(s,side*4.5,-.71),.51,CONCRETE,.74,LOCAL)
    for i in (0,1):
        s=i*b.L
        b.slab(m,s,13.19,6.4,-4.,b.level(s)-.71,CONCRETE,CONCRETE,FAR)
        abutment(m,b,i,CONCRETE)

