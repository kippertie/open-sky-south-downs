"""Travelling surfaces, parapets, piers and open spandrels."""
from .axis import *
from ..members import band
ASPHALT=(91,94,94)
PAINT=(202,199,181)
STEEL=(131,142,146)
CONCRETE=(164,158,147)
LIME=(184,180,157)
BALLAST=(107,95,84)
SOFFIT=(74,77,74)
IRONWORK=(79,92,96)
MAROON=(140,65,48)
TEAL=(95,145,137)
GREEN=(123,164,156)

def strip(m,b,i,j,l,r,o,col,lod,tile=RENDER):
    m.face((b.pt(i,l,o),b.pt(j,l,o),b.pt(j,r,o),b.pt(i,r,o)),col,tile,lod,4.25)

def parapet(m,b,i,j,r,h,w,col,lod,tile=RENDER):
    l=r-.5*w;s=r+.5*w
    al,ar,bl,br=b.pt(i,l),b.pt(i,s),b.pt(j,l),b.pt(j,s)
    p,q,u,v=b.pt(i,l,h),b.pt(i,s,h),b.pt(j,l,h),b.pt(j,s,h)
    m.face([al,bl,u,p],col,tile,lod)
    m.face([br,ar,q,v],col,tile,lod)
    m.face([p,u,v,q],tone(col,1.07),tile,lod)

def row(m,b,i,j,w,oil,col,pavement,tile,o,mode,lod):
    # Positive offset lies to the left. Preserve the longitudinal edge in
    # each pair of triangles for lane heading and rolling contact queries.
    r=.5*w;D=b.deck
    a,c,d,e=b.pt(i,-r,o),b.pt(j,-r,o),b.pt(j,r,o),b.pt(i,r,o)
    q,s,t,u=b.pt(i,-r,o-D),b.pt(j,-r,o-D),b.pt(j,r,o-D),b.pt(i,r,o-D)
    m.face([a,c,d,e],oil,pavement+(32*(mode+1) if mode>=0 else 0),lod,6.)
    m.face([q,s,c,a],col,tile,lod,base=2)
    m.face([t,u,e,d],col,tile,lod,base=2)
    m.face([q,u,t,s],SOFFIT,tile,lod)
    if i<=.005:m.face([u,q,a,e],col,tile,lod)
    if j>=b.L-.005:m.face([s,t,d,c],col,tile,lod)
    x=b.xy(i);y=b.xy(j)
    if lens(x,y)>.01:
        b.suppress(m,x,y,min(q[2],s[2])-.1,max(a[2],c[2])+.74,w+.29)

def deck(m,b,col=STEEL,w=None,o=0.,mode=None,solid=False,spans=None,lanes=0,paint=True):
    if mode is None:mode=2 if b.rail else 1 if b.walk else 0
    if b.transporter:mode=-1
    w=w or b.W;half=.5*w
    texture=FLINT if solid else RENDER
    runs=spans or list(np.linspace(0,b.L,max(3,int(ceil(b.L/(16. if b.major else 21.)))+1)))
    oil,pave=(((91,109,108),ZINC) if b.aqua else (BALLAST,FLINT) if mode==2 else
              ((143,135,121),BOARDS) if mode==1 else (ASPHALT,TAR))
    lod=b.lod
    if b.major and not lanes and mode==0:
        lanes=2 if w<13. else 4 if w<26. else 6 if w>=33 else 4
    for i,j in zip(runs,runs[1:]):
        row(m,b,i,j,w,oil,col,pave,texture,o,mode,lod)
        if not paint:continue
        for sign in (-1,1):
            side=sign*(half-.14)
            if solid and o==0:parapet(m,b,i,j,sign*(half-.24),.91,.51,col,LOCAL,FLINT)
            elif mode>=0:
                y=sign*(half-.08)
                p,q=b.pt(i,y,o+.78),b.pt(j,y,o+.78)
                beam(m,p,q,.18 if b.major else .21,tone(col,1.13),.265,LOCAL,ZINC)
                if b.major:
                    beam(m,b.pt(i,side,o+.21),b.pt(j,side,o+.21),.28,col,.41,LOCAL)
                    for k in np.arange(i,j-.12,(j-i)/max(1,round((j-i)/3.05))):
                        beam(m,b.pt(k,y,o+.29),b.pt(k,y,o+.97),.114,col,lod=CLOSE)
            if b.major and w>4:
                beam(m,b.pt(i,side,o-b.deck+.02),b.pt(j,side,o-b.deck+.02),.5,tone(col,.8),.22,LOCAL)
        if b.aqua:
            strip(m,b,i,j,-half+.27,-half+1.26,.18,LIME,LOCAL,FLINT)
            strip(m,b,i,j,-half+1.28,half-.18,.07,(64,89,90),LOCAL,ZINC)
        elif mode==2:
            # Runtime sleepers are confined to the local layer. Match the
            # one- or two-track silhouette suggested by the effective width.
            for axis in ((0.,) if w<7.5 else (-1.96,1.96)):
                for dx in (-.721,.721):
                    beam(m,b.pt(i,axis+dx,o+.12),b.pt(j,axis+dx,o+.12),.113,IRONWORK,.17,LOCAL,ZINC)
                if b.major:
                    d=(j-i)/max(1,round((j-i)/.85))
                    for x in np.arange(i,j-.1,d):
                        strip(m,b,x,x+.235,axis-1.27,axis+1.27,o+.065,(85,74,61),CLOSE,BOARDS)
        elif mode==0 and w>4.75:
            edge=min(w*.45,w*.5-(1.56 if b.major and w>17. else .73))
            if w>8.6:
                for x in (-edge,edge):
                    strip(m,b,i,j,x-.092,x+.092,o+.104,PAINT,LOCAL)
            if lanes>=4 and b.name!='Queen Elizabeth II Bridge':
                beam(m,b.pt(i,0,o+.41),b.pt(j,0,o+.41),.39,(175,170,161),.83,LOCAL)
            if b.major:
                for k in range(1,lanes):
                    if k*2==lanes and lanes>2 and b.name!='Queen Elizabeth II Bridge':continue
                    x=-edge+2*edge*k/lanes
                    for t in (0.,.5):
                        strip(m,b,i+t*(j-i),i+(t+.2)*(j-i),x-.087,x+.087,o+.107,PAINT,LOCAL)
            elif w>6.45:
                for a in (.02,.53):
                    strip(m,b,i+a*(j-i),i+(a+.16)*(j-i),-.097,.097,o+.089,PAINT,CLOSE)

def piers(m,b,s,col=CONCRETE,lod=None,wide=False,reach=1.,thick=None,offset=0.):
    # Portal columns beneath wide roads and twin section box girders.
    lod=b.lod if lod is None else lod
    w=b.W*reach
    bottom=min(b.floor(s)-2.09,b.level(s)-2.6)
    top=b.level(s)-b.deck+.11+offset
    h=top-bottom
    if h<.32:return
    d=thick or clamp(.11*w+.42,.88,5.5)
    if h>7 and w>16 and not wide:
        for v in (-.266,.266):
            b.slab(m,s,clamp(.18*w,2.73,7.),d,bottom,top-.76,col,None,lod,w*v)
        b.slab(m,s,w*.87,d+.31,top-1.24,top,col,SOFFIT,lod)
        if bottom<.52:b.slab(m,s,w*.85,d*1.89,bottom,max(.84,bottom+2.1),tone(col,.78),tone(col,.92),lod)
    else:b.slab(m,s,w*(.87 if wide else .68),d,bottom,top,col,SOFFIT,lod)

def abutment(m,b,i,col=STONE,depth=2.8,offset=0):
    t=0 if i==0 else b.L
    low=b.floor(t)
    high=b.level(t)+offset
    if high-low>.45:b.slab(m,t,b.W*1.013,depth,low-2.52,high-.08,col,tone(col,.78),b.lod)

def lattice(m,b,u,v,left,right,h1,h2,col,step=10,lod=LOCAL,offset=0.,gauge=.32,both=True):
    # Side girders with rising and falling web diagonals.
    n=max(1,int(round((v-u)/step)))
    s=np.linspace(u,v,n+1)
    lanes=[left,right] if left!=right else [left]
    for x in lanes:
        for i,j in zip(s,s[1:]):
            p=[b.pt(i,x,y+offset)for y in (h1,h2)]
            q=[b.pt(j,x,y+offset)for y in (h1,h2)]
            for k in (0,1):beam(m,p[k],q[k],gauge,col,lod=lod)
            beam(m,p[0],p[1],.75*gauge,col,lod=lod)
            beam(m,p[0],q[1],.72*gauge,col,lod=lod)
            if both:beam(m,p[1],q[0],.62*gauge,col,lod=LOCAL)
def girder(m,b,spacing=54,col=CONCRETE,section=None,omit=(),span=None,offset=0.):
    l,r=section or (0,b.L)
    if r-l<3:return
    count=span or max(1,round((r-l)/spacing))
    for s in np.linspace(l,r,count+1)[1:-1]:
        if not any(u<s<v for u,v in omit):
            piers(m,b,s,col,offset=offset)

def tunnels(m,b,n,col,first=0,last=None,width=None,rise=None,top=1.2,trim=True,openwork=False,offset=0.,material=FLINT):
    # A continuous band of segmental or round arches following the real
    # horizontal curvature and the prepared vertical grade. No polygon
    # across the empty space at the feet of the piers.
    last=last if last is not None else b.L
    length=(last-first)/n
    half=.5*b.W-.31
    gap=min(width or length*.825,length*.91)
    radius=rise if rise else gap*.5
    depth=length-gap
    for j in range(n+1):
        s=first+j*length
        spring=b.level(s)+offset-top-radius
        tall=b.level(s)+offset-b.deck
        bottom=b.floor(s)-3.5
        l=max(first,s-depth*.5) if j>0 else first-depth*.24
        r=min(last,s+depth*.5) if j<n else last+depth*.24
        if j==0 or j==n:
            b.slab(m,s,2.*half+.2,depth*1.22,bottom,tall+.25,col,STONE,b.lod,tile=material)
        elif bottom<tall:
            if openwork and gap>8.6 and spring-bottom>3.7:
                # Paired walls expose the void along the centre of a pierced
                # masonry support, as on the Ouse Valley viaduct.
                for sign in (-1,1):
                    b.slab(m,s,half*.62,depth,bottom,tall+.07,col,STONE,b.lod,sign*half*.69,material)
                b.slab(m,s,half*2,depth,bottom,min(spring,bottom+1.96),col,STONE,b.lod,tile=material)
                b.slab(m,s,half*2,depth,spring-2.24,tall+.12,col,STONE,b.lod,tile=material)
            else:b.slab(m,s,2.*half,depth,bottom,tall+.12,col,STONE,b.lod,tile=material)
            if trim:
                b.slab(m,s,2.*half+.56,depth+.33,spring-.23,spring+.16,tone(col,1.15),STONE,LOCAL,tile=material)
        if j>=n:break
        x=s+length*.5
        N=12 if b.major else 6
        for k in range(N):
            q=k*pi/N;r=(k+1)*pi/N
            a=x-.5*gap*cos(q);v=x-.5*gap*cos(r)
            s0=b.level(a)+offset;s1=b.level(v)+offset
            h=s0-top-radius*(1-sin(q));t=s1-top-radius*(1-sin(r))
            ht=(s0-b.deck+.065,s1-b.deck+.065)
            A,B,C,D=b.xy(a,-half),b.xy(v,-half),b.xy(v,half),b.xy(a,half)
            m.wall(A,B,(h,t),ht,col,material,b.lod,ao=False)
            m.wall(C,D,(t,h),ht[::-1],col,material,b.lod,ao=False)
            m.face([z(D,h),z(C,t),z(B,t),z(A,h)],tone(col,.72),material,b.lod)
            if trim:
                for sign in (-1,1):
                    p=b.at(a,sign*(half+.08),h);o=b.at(v,sign*(half+.08),t)
                    beam(m,p,o,.26,tone(col,1.16),.48,LOCAL,material)
            if b.major and k%2==1:
                back=x-.5*gap*cos((k-1)*pi/N)
                if lens(b.xy(back),b.xy(v))>.03:
                    m.segment(b.xy(back),b.xy(v),half*2,min(h,t),max(ht)+.08,SOLID)
