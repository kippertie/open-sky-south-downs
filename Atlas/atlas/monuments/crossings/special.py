"""Individual profiles for conspicuous British bridge silhouettes."""
from .arches import *

def forth(m,b):
    # Four granite bases under each of the three balanced cantilevers.
    # Anchor positions are measured pier groups on the rail axis.
    red=(147,60,46);lit=(163,67,48)
    b.deck=1.36;deck(m,b,red)
    supports=[(511.8,556.5),(1074.8,1157.9),(1675.3,1722.2)]
    def tube(p,q,d,colour=red,lod=FAR,solid=True):
        if solid:solid_member(m,p,q,d,colour,lod=lod,segments=max(1,round(abs(p[2]-q[2])/9)))
        else:beam(m,p,q,d,colour,lod=lod)
    # Sloping legs converge towards the top and leave the railway corridor
    # open at mid-height. A continuous central lattice carries both tracks.
    def stem(t,side):
        near=b.floor(t)
        lower=min(-3.5,near-2.1) if near<3.6 else min(near-2.1,2.)
        c=b.xy(t,side*16.79)
        frustum(m,c,9.97,lower,9.28,8.21,(127,118,102),STONE,FLINT,FAR,14)
        frustum(m,c,8.56,8.1,10.,8.41,STONE,STONE,FLINT,LOCAL,14,0.,False)
        m.mask(*c,b.bearing(t),16.82,16.82,lower,10.,ALL)
        return z(c,9.7)
    def corner(s,k,t):
        return b.at(s,k*(16.79-10.74*t),10.+101.48*t)
    for u,v in supports:
        for s in (u,v):
            for k in (-1,1):
                tube(stem(s,k),corner(s,k,1.),3.48,lit)
            for g in (.04,.37,.45,1.):
                tube(corner(s,1,g),corner(s,-1,g),2.09)
            for low,high in [(0,.36),(.46,1.)]:
                for k in (-1,1):
                    tube(corner(s,k,low),corner(s,-k,high),1.33,red,LOCAL,False)
        for k in (-1,1):
            for f in (0.,.995):
                tube(corner(u,k,f),corner(v,k,f),3.18)
            for g,h in ((0,1),(1,0)):
                tube(corner(u,k,g),corner(v,k,h),2.58)
                for p in np.arange(0.1,1.,.1):
                    a=corner(u,k,g);d=corner(v,k,h)
                    mid=tuple(x*(1-p)+y*p for x,y in zip(a,d))
                    beam(m,b.at(u+(v-u)*p,k*(16.79-10.74*mid[2]/111.),mid[2]-.93),
                        mid,.59,lit,lod=CLOSE)
    for j,(u,v)in enumerate(supports):
        for sign in (-1,1):
            base=u if sign==-1 else v
            tip=base+sign*(212. if j!=2 or sign==-1 else 214.)
            n=5
            def corner_at(t,k,upper):
                s=base+(tip-base)*t
                y=k*((6.08 if upper else 16.78)*(1-t)+5.21*t)
                h0=111.5 if upper else 10.
                end=b.level(tip)+(6.81 if upper else -5.91)
                h=h0*(1.-t)+end*t
                if not upper:h+=7.2*4*t*(1-t)
                return b.at(s,y,h)
            for k in (-1.,1.):
                for i in range(n):
                    l=i/n;r=(i+1)/n
                    A,B,C,D=(corner_at(t,k,upper)for t,upper in [(l,0),(r,0),(r,1),(l,1)])
                    tube(A,B,3.42-1.82*l,lit)
                    tube(D,C,2.62-1.08*l,lit)
                    tube(B,C,1.83-1.04*l)
                    tube(B,D,2.13-1.34*l)
                    for direction in (0.,1.):
                        X,Y=(A,D)if direction==0. else(B,C)
                        p=b.pt(base+(tip-base)*(l if not direction else r),k*4.6,0.)
                        beam(m,p,X,.96,red,lod=LOCAL)
                    if k<0:
                        tube(C,corner_at(r,-k,1),1.18,red,LOCAL,False)
                        tube(B,corner_at(r,-k,0),1.43,red,LOCAL,False)
                        tube(C,corner_at(l,-k,1),.84,red,LOCAL,False)
            if (j==0 and sign<0)or(j==2 and sign>0):
                b.slab(m,tip,17.5,12.,b.base(tip),b.level(tip)-6.,STONE,STONE,FAR,tile=FLINT)
                b.slab(m,tip,15.2,9.31,b.level(tip)-6.4,b.level(tip)-1.,red,IRONWORK,FAR)
    lattice(m,b,0.,b.L,-4.92,4.92,-6.53,-.38,red,9.7,LOCAL,gauge=.47,both=False)
    for q in (-4.92,4.92): 
        for u,v in zip(b.s[::7],b.s[7::7]):beam(m,b.pt(u,q,-6.38),b.pt(v,q,-6.38),.96,red,lod=FAR)
    for i,v in enumerate(b.row('pier')):
        if v<300. or v>1940.:
            piers(m,b,v,STONE,wide=True,thick=4.24,offset=-4.77)
    for a,c in [(768.,863.),(1369.,1463.)]:
        lattice(m,b,a,c,-5.25,5.25,-5.85,6.82,lit,11.,FAR,gauge=1.03,both=False)
    for t in [246.1,303.,1985.7]:
        b.slab(m,t,15.1,8.9,b.base(t),b.level(t)-2.3,STONE,STONE,FAR,tile=FLINT)
    for i in (0,1):abutment(m,b,i)
BLUE=(71,141,173)
GOLD=(216,164,69)
TURRET=(94,102,108)

def tower_bridge(m,b):
    b.deck=1.46
    deck(m,b,BLUE,lanes=2)
    # Nearest projection of the central mapped bascule road axis. Footpaths
    # curve around the turrets and therefore have a longer station distance.
    mid=float(np.argmin(np.hypot(np.array(b.x)-533673.05,np.array(b.y)-180265.15)))
    central=b.s[int(mid)]
    stations=[central-44.9,central+44.9]
    stone=(184,171,151)
    def turret(p,s,z0,h,r,top):
        frustum(m,p,r,z0,h,r,stone,STONE,FLINT,FAR,8,b.bearing(s))
        frustum(m,p,r*1.14,h-.6,h+.57,r*1.13,ASHLAR,LEAD,FLINT,LOCAL,8,b.bearing(s))
        frustum(m,p,r*1.1,h+.57,h+top,.06,TURRET,None,SLATE,FAR,8,b.bearing(s))
        beam(m,z(p,h+top-.17),z(p,h+top+1.92),.14,GOLD,lod=LOCAL)
        m.mask(*p,0,1.8*r,1.8*r,z0,h+top,ALL)
    for s in stations:
        h=b.level(s);a=b.bearing(s)
        b.slab(m,s,36.81,25.15,-7.5,h-2.7,STONE,LEAD,FAR,tile=FLINT)
        for side in (-1,1):
            c=b.xy(s,side*11.22)
            b.slab(m,s,9.56,20.15,h-3.2,h+44.15,stone,LEAD,FAR,side*11.22,FLINT)
            for dy in (-9.43,9.43):
                for dx in (-3.94,3.94):
                    turret(b.xy(s+dy,side*11.22+dx),s,h-2.66,h+48.56,1.84,10.95)
            for level in [7.72,18.46,32.45,43.89]:
                b.slab(m,s,11.13,20.67,h+level-.68,h+level,ASHLAR,ASHLAR,LOCAL,side*11.22,FLINT)
            for t in (-6.1,-3.1,0.,3.1,6.1):
                for dz in (1.7,10.32,20.83,27.,37.2):
                    g=side*16.11
                    m.pane(b.xy(s+t+.74*side,g),b.xy(s+t-.74*side,g),h+dz,h+dz+3.92,STONE,ARCH,LOCAL)
            low_box(m,quad(c,a,15.61,7.93),h+43.,h+49.2,stone,LEAD,FLINT,SLATE,FAR)
            cap=quad(c,a,16.31,8.6);ridge=[z(b.xy(s+t,side*11.22),h+57.88)for t in (-3.,3.)]
            for j,(p,q)in enumerate(zip(cap,cap[1:]+cap[:1])):
                extra=[ridge[1],ridge[0]] if j==0 else [ridge[0],ridge[1]] if j==2 else [ridge[1 if j==1 else 0]]
                m.face([z(p,h+49.04),z(q,h+49.04)]+extra,TURRET,SLATE,FAR)
            turret(c,s,h+54.,h+57.76,1.26,4.15)
        archway(m,b,s,0.,13.11,h+6.81,h+17.,stone,18.52)
        b.slab(m,s,16.,17.21,h+16.42,h+25.41,stone,STONE,FAR,tile=FLINT)
        b.slab(m,s,32.2,18.12,h+34.11,h+45.87,stone,STONE,FAR,tile=FLINT)
        b.slab(m,s,15.,14.82,h+44.99,h+51.1,stone,LEAD,FAR,tile=FLINT)
        b.slab(m,s,16.,19.12,h+16.02,h+16.92,STONE,STONE,LOCAL,tile=FLINT)
        for side in (-1,1):
            for k in range(-3,4):
                r=k*2.32
                for low in (18.,37.):
                    x=s+(8.83 if low<32 else 9.24)*side
                    m.pane(b.xy(x,r-.71*side),b.xy(x,r+.71*side),h+low,h+low+4.71,WHITE,ARCH,LOCAL)
        # Two slim crests profile the rooftops against the sky.
        for a0 in(-1,1):
            p=b.xy(s+a0*6.62,0.)
            turret(p,s,h+44.61,h+48.99,2.34,7.21)
    u,v=stations
    for y in (-6.42,6.42):
        A=b.at(u,y,45.4);B=b.at(v,y,45.4)
        solid_member(m,A,B,4.16,BLUE,5.71)
        for k in (42.6,47.96):
            beam(m,b.at(u,y,k),b.at(v,y,k),4.74,PEARL,.63,LOCAL)
        lattice(m,b,u+7.,v-7.,y-2.22,y+2.22,30.93,35.12,PEARL,5.9,gauge=.31)
    for j,t in enumerate(stations):
        side=1 if j else -1
        end=t+side*89.19
        b.slab(m,end,27.5,11.42,-4.6,b.level(end),stone,STONE,FAR,tile=FLINT)
        for sign in (-1,1):
            y=sign*8.58
            turret(b.xy(end,y),end,b.level(end)-.6,b.level(end)+10.7,3.3,5.62)
            for k in range(12):
                u=k/12;v=(k+1)/12
                def at(t0):
                    return b.pt(t+(end-t)*t0,y,6.09+(1.-t0)**2*30.)
                p,q=at(u),at(v)
                solid_member(m,p,q,1.,BLUE,1.31)
                P=tuple(list(p[:2])+[p[2]+2.12]);Q=tuple(list(q[:2])+[q[2]+2.12])
                beam(m,P,Q,1.04,PEARL,.89,LOCAL)
                beam(m,p,Q,.56,WHITE,lod=LOCAL)
                beam(m,q,b.pt(t+(end-t)*v,y,.32),.42,BLUE,lod=FAR)
        if not j:girder(m,b,38.,section=(0,end))
        else:girder(m,b,38.,section=(end,b.L))
    lattice(m,b,0.,b.L,-8.65,8.65,-1.69,.95,BLUE,3.8,LOCAL,gauge=.24)
    for i in (0,1):abutment(m,b,i)
def transport(m,b):
    tees=b.name=='Tees Transporter Bridge';col=(74,145,171)if tees else (95,105,103)
    half=87. if tees else 30.5
    centre=b.L*.5;limit=half*(1.49 if tees else 1.67)
    w=6.8 if tees else 9.01
    h=b.z[0];D=11.16 if tees else 5.04
    for side in (-1,1):
        station=centre+side*half;anchor=centre+side*limit
        b.slab(m,station,18.85,15.51,b.base(station),4.8 if tees else 8.,CONCRETE,SOFFIT,FAR)
        for y in(-1,1):
            foot=b.at(station,y*(w*.91),4.52 if tees else 7.51)
            head=b.at(station,y*w*.48,h+D)
            solid_member(m,foot,head,2.12,col,2.81,segments=5)
            for i in (-1,1):
                beam(m,b.at(station+i*5.,y*w*.98,foot[2]),b.at(station+i*1.7,y*w*.48,h+.11),1.22,col,lod=FAR)
            if tees:
                solid_member(m,head,b.at(anchor,y*w*.65,3.2),.85,col,segments=6)
                b.slab(m,anchor,13.25,7.8,-.2,5.7,CONCRETE,STONE,LOCAL)
    x=centre-limit;r=centre+limit
    # A gantry transports a suspended platform. Do not paint a road deck
    # onto the channel below.
    lattice(m,b,x,r,-w*.5,w*.5,0.,D,col,step=8.1,lod=FAR,gauge=.8,both=False)
    for y in (-w*.5,w*.5):
        solid_member(m,b.at(x,y,h),b.at(r,y,h),1.54,col,1.21)
    for k in range(28):
        s=x+(r-x)*k/28
        beam(m,b.at(s,-w*.5,h),b.at(s,w*.5,h),.88,col,lod=LOCAL)
    at=centre+.77*half
    b.slab(m,at,11.,13.52,2.,3.,col,LEAD,LOCAL)
    for y in(-3.,3.):
        for k in (-5.,5.):beam(m,b.at(at+k,y,2.8),b.at(at+k,y,h),.11,DARK,lod=LOCAL)

def kylesku(m,b):
    b.deck=2.21;deck(m,b,(164,161,154))
    mid=b.L*.5
    for sign in [-1,1]:
        s=mid+sign*66.
        for side in [-1,1]:
            p=b.at(s,side*2.,min(4.85,b.floor(s)))
            for k in [-1,1]:
                top=b.pt(s+k*21.,side*2.,-1.95)
                solid_member(m,p,top,2.34,CONCRETE,3.24,end=.51,segments=8)
        b.slab(m,s,11.,9.82,b.base(s),6.81,CONCRETE,STONE,FAR)
    for i in (0,1):abutment(m,b,i)
def guillotine(m,b):
    gull=b.name=='Gull Wing Bridge'
    b.deck=1.34
    deck(m,b,(163,170,172),lanes=2)
    # Locate the moving leaf on the channel, in its normal closed position.
    water=np.flatnonzero(np.asarray(b.g)<.3)
    half=19.25 if gull else 12.1
    mid=b.s[water[len(water)//2]] if len(water) else b.L*.49
    mid=clamp(mid,.3*b.L,.7*b.L)
    for sign in (-1.,1.):
        s=mid+sign*half
        b.slab(m,s,b.W*1.26,6.2,b.base(s),b.level(s)-1.,CONCRETE,STONE,FAR)
        girder(m,b,42. if gull else 23.,section=(0,s) if sign<0 else (s,b.L))
    if gull:
        s=mid+half
        for y in (-b.W*.59,b.W*.59):
            solid_member(m,b.pt(s,y,0.),b.pt(s+13.,y,24.2),2.31,PEARL,3.35,segments=6,end=1.79,cap=True)
            solid_member(m,b.pt(s-9.,y,.52),b.pt(s+13.,y,24.1),1.26,PEARL,1.64,segments=4)
            solid_member(m,b.pt(s+16.,y,21.5),b.pt(s+9.,y,25.22),2.8,PEARL,7.1,segments=2,cap=True)
        beam(m,b.pt(s+13.,-b.W*.59,22.),b.pt(s+13.,b.W*.59,22.),1.74,PEARL,lod=FAR)
    for i in (0,1):abutment(m,b,i)
def carter(m,b):
    red=(145,54,46);b.deck=.62;deck(m,b,red)
    r=b.W*.52
    lattice(m,b,0.,b.L,-r,r,.02,3.14,red,3.86,lod=FAR,gauge=.24,both=False)
    u=.482*b.L
    for sign in (-1.,1.):
        s=b.pt(u,0.,20.11);p=b.at(u,sign*5.47,b.base(u))
        solid_member(m,p,s,1.86,CONCRETE,1.38,segments=5,end=.66,cap=True)
        for j in (-1,1):
            for k in range(1,4):
                q=b.pt(u+18.*k*j,r*sign,3.22)
                solid_member(m,s,q,.23,STEEL,segments=6)
    z=np.linspace(0,b.L,36)
    for a,c in zip(z,z[1:]):
        for y in [-r,r]:
            m.wall(b.xy(a,y*.989),b.xy(c,y*.989),(b.level(a)+.7,b.level(c)+.7),
                   (b.level(a)+2.89,b.level(c)+2.89),(104,147,165),PANES,LOCAL)
        strip(m,b,a,c,-r,r,3.14,STEEL,LOCAL,ZINC)
    girder(m,b,26.,omit=[(u-55.,u+55.)])
def other(m,b):
    t=b.name
    if t=='Tay Bridge':
        b.deck=1.34;deck(m,b,STEEL)
        # More pronounced high girders over the shipping channel.
        for i in range(1,85):
            s=b.L*i/85
            piers(m,b,s,tone(STONE,.8),wide=True,thick=3.15)
        lattice(m,b,0.,b.L,-4.33,4.33,-3.35,-.11,IRONWORK,step=5.1,lod=LOCAL,gauge=.31,both=False)
        lattice(m,b,b.L*.13,b.L*.37,-4.48,4.48,-.8,6.75,IRONWORK,step=7.8,lod=FAR,gauge=.53,both=False)
    elif t=='Tay Road Bridge':
        deck(m,b,CONCRETE);girder(m,b,span=42)
    elif t=='Avonmouth Bridge':
        b.deck=2.74;deck(m,b,STEEL,lanes=8)
        main=86.87
        wet=np.where(np.asarray(b.g)<.01)[0]
        mid=b.s[wet[len(wet)//2]]if len(wet)else b.L*.5
        for a,c in ((0.,mid-main),(mid+main,b.L)):
            girder(m,b,section=(a,c),span=max(1,round(19.*(c-a)/(b.L-main*2))))
        for s in (mid-main,mid+main):piers(m,b,s,thick=5.28)
        for y in (-b.W*.22,b.W*.22):
            for i,j in zip(b.s[::4],b.s[4::4]):
                beam(m,b.pt(i,y,-3.44),b.pt(j,y,-3.44),9.85,LEAD,2.42,LOCAL)
    elif t=='Cleddau Bridge':
        b.deck=3.42;deck(m,b,(151,161,153))
        middle=.54*b.L
        for side in (-1,1):
            s=middle+side*106.5
            piers(m,b,s,wide=True,thick=5.8)
            girder(m,b,110.,section=(0,s)if side==-1 else(s,b.L))
    else:raise ValueError(t)
    for i in (0,1):abutment(m,b,i)

def bespoke(m,b):
    assert b.ok,b.id
    t=b.name
    from . import conwy
    if t=='Conwy Suspension Bridge':conwy.chains(m,b)
    elif t=='Conwy Railway Bridge':conwy.tubular(m,b)
    elif t=='Conwy Road Bridge':conwy.roadway(m,b)
    elif t in SUSPENDED:suspension(m,b)
    elif t in STAYED:stayed(m,b)
    elif t in VIADUCT:viaduct(m,b)
    elif t in TRANSPORTERS:transport(m,b)
    elif t in ('Tyne Bridge','Silver Jubilee Bridge'):through(m,b)
    elif t=='Tower Bridge':tower_bridge(m,b)
    elif t=='Forth Bridge':forth(m,b)
    elif t=='Britannia Bridge':britannia(m,b)
    elif t=='Royal Albert Bridge':railway_arch(m,b)
    elif t=='Pontcysyllte Aqueduct':pontcysyllte(m,b)
    elif t=='Kylesku Bridge':kylesku(m,b)
    elif t in ('Gull Wing Bridge','Michaelson Road Bridge'):guillotine(m,b)
    elif t=='Gateshead Millennium Bridge':gateshead(m,b)
    elif t=='Royal Tweed Bridge':tweed(m,b)
    elif t=='Carter Bridge':carter(m,b)
    else:other(m,b)
