"""Stone viaducts, tied arches and bowstring spans."""
from .cables import *
VIADUCT={
    # arch count, clear span, rise, brick or masonry, colour
    'Ouse Valley Viaduct':(37,9.15,4.61,BRICK,(153,94,72)),
    'Ribblehead Viaduct':(24,13.72,6.86,FLINT,(154,149,131)),
    'Glenfinnan Viaduct':(21,15.24,7.62,RENDER,(153,147,129)),
    'Royal Border Bridge':(28,18.75,9.37,FLINT,(166,155,132)),
    'Welland Viaduct':(82,12.19,6.1,BRICK,(149,91,74)),
    'Chirk Viaduct':(10,18.28,9.14,FLINT,(140,132,117)),
    'Chirk Aqueduct':(10,12.2,6.1,FLINT,(171,160,137))}
def viaduct(m,b):
    n,gap,r,tile,col=VIADUCT[b.name]
    ou=b.name=='Ouse Valley Viaduct'
    b.deck=1.12 if ou else 1.21
    if b.name=='Glenfinnan Viaduct':b.W=6.05
    deck(m,b,col,solid=True)
    tunnels(m,b,n,col,width=gap,rise=r,top=b.deck+(.76 if 'Glenfinnan' in b.name else 1.39),
        openwork=ou,material=tile)
    if ou:
        for j in (0.,1.):
            at=6 if j==0 else b.L-6.
            for sign in (-1,1):
                for shift in (-3.32,3.32):
                    p=b.xy(at+shift,sign*(b.W*.5-.18))
                    bottom=b.level(at+shift)
                    angle=b.bearing(at)
                    low_box(m,quad(p,angle,2.18,1.98),bottom-.79,bottom+.35,LIME,STONE,FLINT,FLINT,FAR)
                    for q in quad(p,angle,1.56,1.2):
                        frustum(m,q,.16,bottom+.31,bottom+2.84,.13,LIME,None,FLINT,LOCAL,6)
                    low_box(m,quad(p,angle,2.26,2.06),bottom+2.72,bottom+3.13,LIME,LEAD,FLINT,ZINC,FAR)
                    m.mask(*p,angle,2.22,1.97,bottom-.41,bottom+3.14,SOLID)
    if b.name=='Glenfinnan Viaduct':
        for j in (8,13):
            s=b.L*j/n
            b.slab(m,s,6.41,4.57,b.floor(s)-2.,b.level(s)-.73,tone(col,.96),col,FAR)
    if b.name=='Ribblehead Viaduct':
        for j in (6,12,18):
            s=b.L*j/n
            b.slab(m,s,8.65,4.7,b.floor(s)-2.,b.level(s)-1.17,col,col,FAR,tile=FLINT)
def arch_rib(m,b,u,v,y,l,h,section,col,panel=12.,depth=0.,tie=False,opposite=True,lod=FAR):
    N=max(10,round((v-u)/panel))
    def at(i,shift=0):
        f=i/N;s=u+(v-u)*f
        return b.at(s,y,l+4.*(h-l)*f*(1-f)+shift)
    for j in range(N):
        p=at(j);q=at(j+1)
        solid_member(m,p,q,section,col,section,lod,segments=2)
        if depth:
            P=at(j,depth);Q=at(j+1,depth)
            beam(m,P,Q,section*.83,col,lod=lod)
            beam(m,p,P,.64*section,col,lod=LOCAL)
            beam(m,p,Q,.52*section,col,lod=lod)
            beam(m,q,P,.43*section,col,lod=LOCAL)
        if tie and j>0:
            s=u+(v-u)*j/N
            beam(m,p,b.pt(s,y,-.21),section*.33,col,lod=LOCAL)
            if j%2==0 and y>0. and opposite:
                cross=b.at(s,-y,p[2]+depth)
                beam(m,cross,at(j,depth),.56*section,col,lod=lod)
                if depth:
                    beam(m,cross,at(j+1,depth),.34*section,col,lod=LOCAL)
def through(m,b):
    tyne=b.name=='Tyne Bridge'
    col=(62,111,93)if tyne else (149,182,154)
    if tyne:
        u,v=114.,276.;l,h=4.65,55.6;d=5.21
    else:
        u,v=164.,494.;l,h=6.2,85.;d=6.62
    b.deck=2.12
    deck(m,b,col,lanes=4)
    for y in (-1,1):
        x=y*(b.W*.5-.37)
        arch_rib(m,b,u,v,x,l,h,1.36 if tyne else 1.68,col,panel=9.87,depth=d,tie=True)
    for s in [u,v]:
        level=b.level(s)
        b.slab(m,s,b.W+3.,7.8,b.base(s),l+2.,STONE,STONE,FAR,tile=FLINT)
        if tyne:
            for z in (-1.,1.):
                t=s+(-1 if s==u else 1)*9.55
                b.slab(m,t,7.39,10.08,b.base(t),level+12.6,STONE,STONE,FAR,z*(b.W*.5+2.48),FLINT)
                b.slab(m,t,8.,10.76,level+12.3,level+13.34,ASHLAR,LEAD,FAR,z*(b.W*.5+2.48),FLINT)
        else:
            side=-1 if s==u else 1
            x=s+side*76.
            piers(m,b,x,col=STONE)
            for q in (-.48,.48):
                beam(m,b.at(s,q*b.W,l),b.pt(x,q*b.W,-.41),1.45,col,lod=FAR)
    for x,y in [(0.,u),(v,b.L)]:
        girder(m,b,51.,section=(x,y))
        lattice(m,b,x,y,-b.W*.48,b.W*.48,-3.8,-.1,col,step=7.1,gauge=.37)
    for i in (0,1):abutment(m,b,i)
def gateshead(m,b):
    b.deck=.94;col=(224,226,222)
    deck(m,b,col)
    s,e=14.,b.L-14.
    p,q=b.xy(s),b.xy(e)
    f,L=frame(p,q)
    def apex(t):
        y=sin(t*pi)
        return z(f(L*t, -13.5*y),b.level(s)*(1.-t)+b.level(e)*t+41.2*y)
    for j in range(36):
        i=j/36;k=(j+1)/36
        solid_member(m,apex(i),apex(k),1.82,col,2.17,FAR,segments=2)
        if j%2 and j>1:
            beam(m,apex(i),b.pt(s+(e-s)*i,-2.3,.4),.137,col,lod=LOCAL)
    for point in [s,e]:
        b.slab(m,point,9.63,8.77,b.base(point),b.level(point),CONCRETE,STONE,FAR)

def railway_arch(m,b):
    # Saltash's paired upper tubes and lower suspended chains.
    col=(108,128,136);b.deck=1.52
    deck(m,b,col)
    mid=.472*b.L
    posts=[mid-138.68,mid,mid+138.68]
    for s in posts:
        b.slab(m,s,12.,8.2,b.base(s),b.level(s)+.76,STONE,STONE,FAR,tile=FLINT)
        for a in (-1,1):
            b.slab(m,s,2.31,4.8,b.level(s)-.41,b.level(s)+11.3,col,STEEL,FAR,a*4.07)
        b.slab(m,s,11.1,5.,b.level(s)+9.74,b.level(s)+11.48,col,STEEL,FAR)
    for u,v in zip(posts,posts[1:]):
        for y in (-4.07,4.07):
            arch_rib(m,b,u,v,y,b.level(mid)+10.7,b.level(mid)+25.,2.46,col,8.2,tie=True)
            prev=None
            for j in range(21):
                t=j/20;s=u+t*(v-u)
                p=b.pt(s,y,10.4-9.73*4*t*(1-t))
                if prev:beam(m,prev,p,.61,IRONWORK,lod=FAR)
                prev=p
    for a,z0,n in [(0,posts[0],8),(posts[2],b.L,9)]:
        girder(m,b,section=(a,z0),span=n,col=STONE)
        lattice(m,b,a,z0,-3.08,3.08,-2.97,.22,col,5.,gauge=.23)
def pontcysyllte(m,b):
    b.deck=1.21;b.aqua=True;b.walk=True
    deck(m,b,(75,83,78))
    first=(b.L-307.)*.5
    stations=np.linspace(first,first+307.,20)
    for s in stations:
        high=b.level(s)-3.8
        bottom=b.floor(s)-2.7
        if high<=bottom:continue
        c=b.xy(s)
        solid_member(m,z(c,bottom),z(c,high),4.18,(168,151,130),5.09,FAR,FLINT,end=.66,cap=True)
        b.slab(m,s,4.82,3.61,high-.91,high+.48,STONE,STONE,FAR,tile=FLINT)
    for x,y in zip(stations,stations[1:]):
        for k in (-1,1):
            arch_rib(m,b,x,y,1.51*k,b.level(x)-3.85,b.level(x)-1.22,.36,(75,83,76),2.1,depth=.39)
    for i in (0,1):abutment(m,b,i)
def britannia(m,b):
    # The railway is below the road. The towers rise through both.
    b.deck=1.52;col=(139,135,119)
    deck(m,b,(131,150,157),w=b.W,mode=0,lanes=2)
    deck(m,b,(91,102,103),w=10.,o=-9.45,mode=2)
    stations=[0.,91.55,243.19,394.77,b.L]
    for s in stations:
        x=b.level(s)
        if s>0 and s<b.L:
            top=64.69 if s==243.19 else 59.22
            b.slab(m,s,b.W+3.,14.3,b.base(s),x-10.5,col,STONE,FAR,tile=FLINT)
            for y in (-1,1):
                b.slab(m,s,3.38,14.3,x-10.62,top-1.2,col,STONE,FAR,9.56*y,FLINT)
            b.slab(m,s,22.52,14.3,x+10.3,top-.83,col,STONE,FAR,tile=FLINT)
            b.slab(m,s,23.6,15.3,top-1.54,top,STONE,LEAD,LOCAL,tile=FLINT)
    for i,(a,c) in enumerate(zip(stations,stations[1:])):
        if 0<i<len(stations)-2:
            for y in (-4.56,4.56):
                arch_rib(m,b,a,c,y,5.8,b.level(.5*(a+c))-16.25,1.62,STEEL,8.,depth=2.5)
                for t in np.arange(0.,1.,.0714):
                    k=a+(c-a)*t
                    beam(m,b.at(k,y,5.8+21.2*4.*t*(1.-t)),b.pt(k,y,-10.),.52,STEEL,lod=LOCAL)
        else:girder(m,b,44.,col,section=(a,c),offset=-9.45)
    lattice(m,b,0.,b.L,-5.83,5.83,-9.77,-1.43,IRONWORK,step=9.24,lod=LOCAL,gauge=.66)
def tweed(m,b):
    deck(m,b,CONCRETE)
    stations=np.cumsum([0.,50.1,74.4,95.5,108.5])+36.11
    for s in stations:piers(m,b,s,CONCRETE,wide=True,thick=3.36)
    for a,c in zip(stations,stations[1:]):
        for k in (-1,0,1):
            h=b.level(.5*(a+c))-2.37;z0=h-.104*(c-a)
            arch_rib(m,b,a,c,k*4.88,z0,h,1.37,CONCRETE,panel=5.0)
            for f in np.arange(.1,.99,.1):
                t=a+(c-a)*f
                beam(m,b.at(t,k*4.88,z0+(h-z0)*4.*f*(1-f)),b.pt(t,k*4.88,-1.),.57,CONCRETE,lod=LOCAL)
    for i in (0,1):abutment(m,b,i)
