"""The deep approach viaducts, suspension chains and fan stays."""
from .decks import *
from ..members import circle
PEARL=(206,209,203)
ROPE=(148,157,158)
CHAIN=(77,89,84)
SUSPENDED={'Severn Bridge','Humber Bridge','Clifton Suspension Bridge','Menai Bridge','Forth Road Bridge','Tamar Bridge'}
STAYED={'Queen Elizabeth II Bridge','The Mersey Gateway','Queensferry Crossing','Prince of Wales Bridge','Kessock Bridge'}
def solid_member(m,p,q,width,col,depth=None,lod=FAR,tile=RENDER,segments=1,end=1.,cap=False):
    beam(m,p,q,width,col,depth,lod,tile,cap,end)
    # Long inclined members use stepped contacts along the visible axis.
    length=lens(p,q)
    if length<.2:
        if abs(p[2]-q[2])>.06:m.mask(*p[:2],0.,width,depth or width,min(p[2],q[2]),max(p[2],q[2]),SOLID)
        return
    for i in range(segments):
        def pos(t):return tuple(x+(y-x)*t/segments for x,y in zip(p,q))
        a,b=pos(i),pos(i+1)
        D=.5*(depth or width)
        m.segment(a,b,width,min(a[2],b[2])-D,max(a[2],b[2])+D,SOLID)
def footing(m,b,s,size,level=4.1,width=1.13):
    z0=b.base(s)
    upper=max(z0+3.2,level)
    m.mask(*b.xy(s),b.bearing(s),size+16.,width*b.W+22.,z0,upper+5.14,TREE)
    b.slab(m,s,width*b.W,size,z0,upper,tone(CONCRETE,.84),CONCRETE,FAR)
    b.slab(m,s,width*b.W+.92,size+.85,upper-.54,upper+.18,CONCRETE,CONCRETE,LOCAL)
    return upper
def archway(m,b,s,o,span,bottom,top,col,thick,sign=1):
    # Curved head at a gateway, connecting two vertical piers.
    p=s-thick*.5;q=s+thick*.5
    for j in range(10):
        a=pi*j/10;w=pi*(j+1)/10
        u=o-.5*span*cos(a);v=o-.5*span*cos(w)
        h=bottom+.5*span*sin(a);k=bottom+.5*span*sin(w)
        m.wall(b.xy(q,u),b.xy(q,v),(h,k),top,col,FLINT,FAR,ao=False)
        m.wall(b.xy(p,v),b.xy(p,u),(k,h),top,col,FLINT,FAR,ao=False)
        m.face([b.at(p,u,h),b.at(p,v,k),b.at(q,v,k),b.at(q,u,h)],tone(col,.73),FLINT,LOCAL)
        for t in (p-.09,q+.09):
            beam(m,b.at(t,u,h),b.at(t,v,k),.27,tone(col,1.12),.47,LOCAL,FLINT)
def stone_gate(m,b,s,r,high,menai):
    z=b.level(s)
    col=(159,149,133) if menai else (173,152,125)
    width=2*r+3.32;depth=8.8 if menai else 7.3
    start=b.floor(s)-3.76
    if menai:
        m.mask(*b.xy(s),b.bearing(s),depth+22.,width+17.,start,high,TREE)
        b.slab(m,s,width+1.37,depth+.84,start,z-.3,col,STONE,FAR,tile=FLINT)
    elif start<z-3.5:
        b.slab(m,s,width+2.4,depth+6.62,start,z-.16,col,STONE,FAR,tile=FLINT)
        frustum(m,b.xy(s+2),width*.64,start,z-1.8,width*.61,tone(col,.97),STONE,FLINT,FAR,16,b.bearing(s))
    for sign in (-1,1):
        p,q=b.at(s,r*sign,z-.82),b.at(s,(r-.42)*sign,high+.38)
        # Broad masonry pilasters and slightly battered outer faces.
        z0=b.floor(s) if not menai else z-1
        beam(m,p,q,depth*.91,col,3.64,FAR,FLINT,True,.84)
        b.slab(m,s,3.54,depth*.93,z-.8,high-.4,col,STONE,FAR,r*sign,FLINT)
        for g in (z+1.6,high-4.8,high-.54):
            b.slab(m,s,3.92,depth+.21,g-.2,g+.12,tone(col,1.2),STONE,LOCAL,r*sign,FLINT)
    if menai:
        b.slab(m,s,1.41,depth,z-.56,z+9.7,col,STONE,FAR,tile=FLINT)
        for side in (-1,1):
            archway(m,b,s,side*(r-.98)*.5,r-2.32,z+5.13,z+9.88,col,depth-.27)
        b.slab(m,s,width-.14,depth-.21,z+9.54,high-.25,col,STONE,FAR,tile=FLINT)
        b.slab(m,s,width+.18,depth+.6,high-.6,high+.36,tone(col,1.09),STONE,FAR,tile=FLINT)
    else:
        b.slab(m,s,width-.92,depth*.8,high-5.3,high-.45,col,STONE,FAR,tile=FLINT)
        b.slab(m,s,width+1.3,depth+.81,high-.73,high+.33,(194,177,142),STONE,FAR,tile=FLINT)
        for j in (-1,1):
            for i in (-1,1):
                beam(m,b.at(s+i*2.89,j*(r+1.61),z),b.at(s+i*2.41,j*(r+1.23),high-.55),
                     .87,tone(col,1.11),.68,LOCAL,FLINT)
    for side in (-1,1):
        b.slab(m,s,3.16,4.3,high+.14,high+1.14,IRONWORK,LEAD,LOCAL,side*r)

def suspension(m,b):
    name=b.name
    small=name in ('Clifton Suspension Bridge','Menai Bridge')
    se=name=='Severn Bridge';hu=name=='Humber Bridge';forth=name=='Forth Road Bridge'
    tamar=name=='Tamar Bridge';menai=name=='Menai Bridge'
    r=.5*b.W-.22
    if small:r=.5*b.W-.08 if menai else 4.89
    if tamar:r=8.7
    if forth:r=12.61
    if hu:r=11.96
    if se:r=11.91
    # Where the lateral walks sit outboard, the towers pass through the deck.
    col=(176,170,159) if hu else (114,133,145) if forth else (162,174,166) if tamar else PEARL
    p=b.row('pylon') or [b.L*.523-167.5,b.L*.523+167.5]
    if not menai and small:p=[2.34,b.L-2.34]
    # Side-leg peaks, distinct from the road and crossbeam samples. See
    # towns/bridge_facts.md. Leave clearance for the upper portal caps.
    if menai:p=[65.71,238.95];heights=[52.47,52.51]
    elif se:p=[507.96,1492.51];heights=[135.91,135.72]
    elif hu:p=[522.39,1933.71];heights=[161.66,162.95]
    elif small:heights=[105.10,106.1]
    else:heights=[156. if forth else 75.4 if tamar else b.level(s)+25.95 for s in p]
    b.deck=1.21 if small else 2.67 if se else 2.92 if hu else 1.57
    deck(m,b,CHAIN if small else col,lanes=2 if small else (3 if tamar else 4))
    for sign,t in enumerate(p):
        high=heights[sign];h=b.level(t)
        if small:
            stone_gate(m,b,t,r,high,menai)
            continue
        f=footing(m,b,t,11.8 if tamar else 18.62,4.72)
        # Slender steel box uprights or the much heavier concrete portals at Humber.
        width=4.97 if hu else 4.11 if se else 3.23 if forth else 2.68
        for a in (-1,1):
            b.slab(m,t,width,width*1.28,f-.56,high+1.64,col,col,FAR,a*r)
            for v in (-1,1):
                beam(m,b.at(t+v*width*.637,a*r,f),b.at(t+v*width*.637,a*r,high),
                    .25,tone(col,.81),width*.15,LOCAL)
            b.slab(m,t,width*1.12,width*1.44,high+.95,high+1.8,tone(col,.94),col,LOCAL,a*r)
        stations=[f+.9,h-4.63,h+(high-h)*.49,high-4.85]
        if hu:stations=[f+3.8,h-5.,h+27.,h+64.,high-5.25]
        if forth:stations=[f+1.76,h-5.62,h+31.,high-34.,high-5.8]
        for level in stations:
            b.slab(m,t,r*2.,width*.87,level-1.74,level+1.48,col,col,FAR)
        if forth or tamar:
            for i,j in zip(stations,stations[1:]):
                for a in (-1,1):beam(m,b.at(t,a*r,i),b.at(t,-a*r,j),width*.52,col,lod=FAR)
    left,right=p;span=right-left
    if forth:side=(408.,408.)
    elif se:side=(310.,309.)
    elif hu:side=(left-4.,b.L-right-4.)
    elif tamar:side=(left-2.,b.L-right-2.)
    else:side=(left-1.,b.L-right-1.)
    ends=[max(0.,left-side[0]),min(b.L,right+side[1])]
    if se or forth:
        for a,c in [(0.,ends[0]),(ends[1],b.L)]:
            girder(m,b,56.,section=(a,c))
            t=c if a==0 else a
            b.slab(m,t,b.W*.75,25.2,b.base(t),b.level(t)+.14,CONCRETE,STONE,FAR)
    elif menai:
        tunnels(m,b,3,(159,151,136),0,p[0],width=15.6,rise=8.63,top=3.51)
        tunnels(m,b,4,(159,151,136),p[1],b.L,width=16.2,rise=9.7,top=4.13)
    if not small:
        for end in ends:
            for a in (-1,1):
                b.slab(m,end,5.4,13.,b.base(end),b.level(end)+3.35,tone(CONCRETE,.88),STONE,LOCAL,a*r)
    rope=CHAIN if small else (156,164,165) if forth else (187,193,189)
    thick=.39 if small else .89 if hu or forth else .68
    for j,(s,t)in enumerate(zip([ends[0],left,right],[left,right,ends[1]])):
        if t-s<3.:continue
        count=max(3,int(round((t-s)/(4.42 if small else 13.4))))
        if count%2:count+=1
        ceiling,finish=([b.level(s)+2.5,*heights][j],[*heights,b.level(t)+2.5][j])
        sag=(.5*(ceiling+finish)-b.level(.5*(s+t))-(4.21 if small else 7.6)) if j==1 else .109*abs(ceiling-finish)
        def top(u):return ceiling+(finish-ceiling)*u-4.*sag*u*(1.-u)
        for side in (-1,1):
            y=side*r
            for i in range(count):
                u=i/count;v=(i+1)/count;d=s+(t-s)*u;e=s+(t-s)*v
                k=top(u);l=top(v)
                solid_member(m,b.at(d,y,k),b.at(e,y,l),thick,rope)
                if small:
                    layers=2 if menai else 3
                    for layer in range(1,layers):
                        drop=layer*(.63 if menai else .46)
                        beam(m,b.at(d,y,k-drop),b.at(e,y,l-drop),.245,CHAIN,.26,LOCAL)
                if i and (j==1 or not small):
                    tilt=.47*(t-s)/count*(-1 if i%2 else 1) if se or hu else 0.
                    h=b.level(d+tilt)
                    if k-h>.9:
                        beam(m,b.at(d+tilt,y,h-.25),b.at(d,y,k),.108 if small else .172,rope,lod=LOCAL)
                        if i%2==0 or small:
                            m.mask(*b.xy(d,y),b.bearing(d),abs(tilt)+.32,.23,h,k,SOLID)
    if small and not menai:
        # The three visible chains are anchored into the rock beyond both
        # sandstone portals. The mapped roadway starts between their bases.
        for anchor,sgn in [(left,-1),(right,1)]:
            for sign in (-1,1):
                start=b.pt(anchor,sign*r,25.9)
                q=b.xy(anchor+sgn*62.,sign*r)
                stop=z(q,max(height(*q)+.65,b.level(anchor)+.21))
                solid_member(m,start,stop,.45,CHAIN,.67,segments=8)
                beam(m,(start[0],start[1],start[2]-.91),stop,.29,CHAIN,lod=LOCAL)
    lattice(m,b,0.,b.L,-b.W*.48,b.W*.48,-b.deck-.91,-.17,CHAIN if small else col,
            4.4 if small else 8.1,LOCAL if small or forth else CLOSE,gauge=.18 if small else .31,both=False)
    for i in (0,1):abutment(m,b,i)

def stayed(m,b):
    name=b.name
    dart=name=='Queen Elizabeth II Bridge';pow=name=='Prince of Wales Bridge'
    qf=name=='Queensferry Crossing';mersey=name=='The Mersey Gateway';kess=name=='Kessock Bridge'
    single=qf or mersey
    col=(182,184,178)if pow or mersey else (195,202,203) if dart or qf else (112,148,167)
    p=b.row('pylon') or [b.L*.58-120,b.L*.58+120]
    if qf:peaks=[207.]*3;sides=(219.,225.)
    elif mersey:p=[808.88,1127.12,1421.77];peaks=[125.,80.,110.];sides=(205.,181.)
    elif dart:p=[1236.54,1685.66];peaks=[137.53,134.26];sides=(118.,118.)
    elif pow:p=[2325.14,2781.01];peaks=[149.49,149.96];sides=(247.,249.)
    else:peaks=[b.level(s)+45. for s in p];sides=(102.,102.)
    b.deck=2.57 if not kess else 1.68
    deck(m,b,col,lanes=6 if pow or mersey else 4)
    ends=[max(0.,p[0]-sides[0]),min(b.L,p[-1]+sides[1])]
    for i in (0,1):
        a,c=(0.,ends[0]) if i==0 else (ends[1],b.L)
        documented=[t for t in b.row('pier') if a+4.<t<c-4.]
        if documented:
            for s in documented:piers(m,b,s)
        else:girder(m,b,span=round((c-a)/(78 if pow else 68 if dart or kess else 65.)),section=(a,c))
        piers(m,b,ends[i])
        abutment(m,b,i)
    for j,t in enumerate(p):
        peak=peaks[j];floor=b.level(t)-3.64
        base=footing(m,b,t,16.51 if qf else 13.91,3.7,.98)
        radius=18.56 if pow else 10.57 if dart else .5*b.W-.55
        if single:
            solid_member(m,b.at(t,0,base-.65),b.at(t,0,peak),8.67 if qf else 7.3,col,
                        10.58 if qf else 7.5,end=.58,cap=True)
            b.slab(m,t,b.W*.91,7.3,floor-1.88,floor+.94,col,col,FAR)
            for sign in (-1,1):
                solid_member(m,b.at(t,sign*2.,floor-14.),b.at(t,sign*b.W*.33,floor),3.97,col,3.25,segments=4)
        else:
            for side in (-1,1):
                r=side*radius
                solid_member(m,b.at(t,r,base-.26),b.at(t,r,floor+2.71),5.07,CONCRETE,4.6,end=.89)
                solid_member(m,b.at(t,r,floor),b.at(t,r*(.79 if kess else 1),peak),4.7 if pow else 3.6,col,
                             4.24 if not kess else 3.58,segments=2,end=.71,cap=True)
            b.slab(m,t,2*radius,5.33,floor-1.38,floor+1.2,col,col,FAR)
            if not dart:
                b.slab(m,t,2*radius,3.65,peak-6.6,peak-3.74,col,col,FAR)
        for left in (-1,1):
            # Overlapping centre fans distinguish the three-tower bridges.
            if j==0 and left==-1:L=t-ends[0]
            elif j==len(p)-1 and left==1:L=ends[1]-t
            else:L=abs(p[j+left]-t)*(.564 if qf else .494)
            count=23 if qf else 16 if pow else 14 if mersey else 11 if dart else 8
            for k in range(1,count+1):
                u=k/count;K=t+left*L*(.12+.88*u)
                z0=floor+(peak-floor)*(.46+.52*u)
                for sign in (-1,1):
                    r0=sign*(1.26 if single else radius*(.79 if kess else 1.))
                    r1=(sign*2.17 if qf else sign*(.38*b.W if mersey else radius))
                    width=.238 if not qf else .293
                    x,y=b.at(t,r0,z0),b.pt(K,r1,.32)
                    beam(m,x,y,width,(164,173,173),lod=FAR if k%2 else LOCAL)
                    if (k==count or k%3==0)and (not qf or sign<0):
                        for a in range(9):
                            i=t+(K-t)*a/9;h=t+(K-t)*(a+1)/9
                            p0=b.xy(i,r0+(r1-r0)*a/9);p1=b.xy(h,r0+(r1-r0)*(a+1)/9)
                            z1=z0+(y[2]-z0)*a/9;z2=z0+(y[2]-z0)*(a+1)/9
                            m.segment(p0,p1,.34,min(z1,z2)-.03,max(z1,z2)+.1,SOLID)
