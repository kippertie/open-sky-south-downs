"""Sea-cut arches, reefs and detached stacks. All coordinates are BNG/ODN.

Run python -m atlas.coast.rocks and add cache/monuments/shore when packing.
The original height raster supplies crests and profiles. The asymmetric
opening, undercut and fracture detail are deliberately interpretive.
"""
import math, json,random
from math import hypot,sin,cos,pi,sqrt,atan2,ceil,exp
from pathlib import Path
from ..monuments.model import Model, SRC, SEACUT, TREE, SOLID, ROCK, FAR, LOCAL, CLOSE, tone, between, frame, z
from ..monuments.region import verify
import numpy as np
OUT=SRC/'monuments'/'shore'
def bound(x):return min(1,max(0,x))
def step(x):
    t=bound(x);return t*t*(3-2*t)
def ramp(x,profile):
    for j,b in enumerate(profile[1:]):
        a=profile[j]
        if x<=b[0]:
            f=bound((x-a[0])/(b[0]-a[0]))
            return [u+(v-u)*f for u,v in zip(a[1:],b[1:])]
    return profile[-1][1:]
def field(x,y):
    return .395*sin(1.17*x+.61*y)+.251*sin(.518*x-.957*y)+.184*sin(2.913*x+.33*y)+.172*sin(1.26*x-2.18*y)
def tint(c,q=1):return tuple(int(max(2,min(251,x*q))) for x in c)
def palette(pos,chalk=False):
    x,y,z=pos
    # Darker basal apron. The lowest tide band and wet edges are
    # lit separately in the material at the same height on every rock.
    level=.22*x+.054*y+z
    n=field(x+.39*y,.73*level)
    iron=step(.34+.84*field((x-y)*.37,level*.52))
    colour=(227+5*n,225+3*n-4*iron,215+6*n-12*iron) if chalk else (172+8*n+14*iron,154+3*n+8*iron,129+6*n-4*iron)
    base=step((z-1.7-.52*n)/3.72)
    return [v*(.813+base*.187)*(.941+.09*n)for v in colour]
def patch(m,pts,pigment,light=1.,lod=FAR,chalk=False,cap=None):
    # Long-range rock shading uses ground coordinates. Supply a sensible
    # small flint fallback to the software preview as well.
    uv=[(cap(p),97.) if cap else (0.,0.)for p in pts]
    m.face(pts,tint(pigment,light),ROCK,lod,uv=uv)
def stitch(m,rings,light,colour,poles=True,lod=FAR,chalk=False,cap=None):
    # Rings ordered counterclockwise along the axis. Each common edge
    # reuses the identical quantised vertex, including the terminal fans.
    n=len(rings[0])
    for i,(a,b) in enumerate(zip(rings,rings[1:])):
        for j in range(n):
            k=(j+1)%n
            pts=[a[j],a[k],b[k],b[j]]
            if (i+j)%2:pts=pts[1:]+pts[:1]
            pigment=colour(pts[0])
            patch(m,pts,pigment,light(i,j,pts[0]),lod,chalk,cap)
    if poles:
        for r in (rings[0][::-1],rings[-1]):
            p=tuple(np.mean(r,axis=0))
            for j in range(n):
                pts=[p,r[j],r[(j+1)%n]]
                patch(m,pts,colour(r[j]),1.,lod,chalk,cap)
def knob(m,p,d,seed=1,colour=palette,lod=LOCAL,chalk=False):
    # Angular outcrop or fallen joint block. No trees are planted on
    # stacks because the rock profile stands in for all of the returns.
    x,y,h=p;l,w,s=d
    k=7 if l<2 else 11
    phi=seed*2.741
    rings=[]
    for j,(f,r) in enumerate([(-1.,.77),(-.45,1.),(.43,.81),(.91,.52),(1.,.19)]):
        nodes=[]
        for i in range(k):
            a=2*pi*i/k+phi+j*.069
            q=r*(.998+.108*sin(4.56*i+.347*j+phi)+.086*cos(8.7*i+.51*phi-1.45*j))
            nodes.append((x+l*(q*cos(a)-.22*f),y+w*(q*sin(a)+.053*f),h+s*(f+.14*q*cos(5*a+phi))))
        rings.append(nodes)
    stitch(m,rings,lambda i,j,p:.85+.13*i/4,colour,True,lod,chalk)
# Effective profiles at one-metre CEH pixel centres. The narrowest visible
# sections are six to eight metres thick at half height. The raster merges
# their tops with the water, so the base widths are estimated separately.
#  easting   crest N   height   S edge    N edge
DOOR=[
 (481.3,197.,2.95,196.9,197.2),(482.5,197.4,3.9,195.1,199.8),
 (483.6,197.2,5.3,193.75,200.5),(484.2,197.35,8.35,193.15,200.7),
 (485.4,196.45,14.9,192.73,201.85),(486.3,196.35,17.55,192.14,202.6),
 (487.5,196.5,20.46,192.38,202.8),(488.2,196.4,21.4,192.69,203.05),
 (489.6,196.,23.78,193.18,202.6),(491.6,195.6,25.17,193.14,201.6),
 (493.5,196.2,25.9,193.2,201.55),(495.6,196.1,25.75,193.57,201.4),
 (497.6,196.4,25.1,193.84,201.18),(499.4,196.4,24.45,194.,201.16),
 (501.5,196.3,24.83,193.85,201.16),(503.6,196.3,25.11,193.74,201.46),
 (505.5,196.3,25.98,193.66,201.64),(507.5,196.6,25.75,193.48,201.7),
 (509.4,196.9,25.49,193.12,201.97),(511.6,197.24,25.4,192.68,202.1),
 (513.5,197.55,24.71,192.52,202.36),(515.5,197.85,23.94,192.35,202.97),
 (517.5,198.48,21.58,192.57,203.11),(519.5,198.39,21.78,192.69,203.54),
 (521.5,198.28,20.74,192.69,204.5),(524.5,198.15,19.87,193.1,204.62),
 (528.5,198.05,19.55,193.13,204.66),(531.5,198.42,20.53,193.33,205.1),
 (533.5,198.1,22.23,193.26,205.9),(536.5,198.,23.04,193.26,206.62),
 (539.5,197.8,24.47,193.53,207.27),(543.7,196.8,26.43,194.13,208.9),
 (546.,197.,28.37,194.61,208.71)
]
# The mapped 'natural=arch' point fixes the locality. The hole itself
# cannot be observed in the height grid. The mark in the open cliff line
# covers almost twice the width apparent in views from the beach.
SOFFIT=[
 (481.3,-2.),(496.33,-2.),(496.84,.8),(497.46,2.32),(497.24,4.26),
 (497.52,6.02),(498.11,7.78),(498.46,8.3),(499.64,9.41),
 (500.68,10.83),(501.3,11.78),(502.4,12.1),(503.32,12.73),
 (504.54,13.06),(506.26,13.11),(507.6,12.74),(508.85,11.98),
 (509.53,11.26),(510.67,10.26),(511.17,9.56),(511.59,7.71),
 (512.25,7.02),(512.86,5.22),(513.1,3.88),(513.65,1.92),
 (514.16,1.2),(514.64,-2.),(546.,-2.)]
def durdle(m):
    # A family of closed Y-Z sections with an eccentric, jagged ridge.
    # The paired stations allow the lower lip to undercut both walls.
    knots=[]
    for a,b in zip(SOFFIT,SOFFIT[1:]):
        n=ceil(hypot(b[0]-a[0],b[1]-a[1])/.679)
        knots.extend(between(a,b,i/n)for i in range(n))
    knots.append(SOFFIT[-1])
    rings=[];N=26;H=10
    for i,(x,bottom) in enumerate(knots):
        c,h,l,r=ramp(x,DOOR)
        # The eastern end extends inside the measured slope. Narrow and
        # lower the last courses until there is no visible vertical cap.
        bury=step((x-535.)/10.8)
        l+=(c-l)*.94*bury;r+=(c-r)*.94*bury;h-=9.28*bury
        half=min(c-l,r-c)
        topx=x+.245*field(x*.95,4.)
        apex=h+.31*field(x*.76,h*.116)+.12*sin(x*4.17)
        water=max(0,bottom)
        depth=apex-bottom
        def section(side,t):
            # Side walls taper mostly in the upper 17 percent. Sloping
            # joints and two planes of larger fracture disturb the bedding.
            outside=(l if side<0 else r)
            z=bottom+t*depth
            fa=field(x*.75-.11*z,.37*z+.65*side)
            fb=field(x*1.41+.346*z,z*.83)
            lip=step((t-.71)/.31)
            wave=.62*step((4.35-z)/3.16)*step((z+.57)/1.56)
            shade=.69*step((.31-t)/.31)*step((water-.5)/4.)
            sway=.38*field(x*.57+z*.31,z*.46+side)
            span=.935-.49*lip-.13*step((t-.42)*2.)+.048*fa+.024*fb
            span*=.98+.14*(1-step((z+1)/2.27))
            toe=(outside-c)*span
            qx=x+.21*fa+.11*fb+.021*(z-apex)+.114*side*lip
            qx+=(.52*side+.11*fb)*(1.-t)*step((bottom+1.)/3.3)
            deform=min(1.,(r-l)*.23)
            if x<484.3 or x>541.:shade*=deform
            y=c+toe+deform*(sway+side*(.21*fb+.31*fa-wave-shade))
            zz=z+.24*fa+.096*fb+.14*(1.-t)*sin(x*1.3)
            return (380000+qx,80000+y,zz)
        a=[section(-1,j/N)for j in range(N+1)]
        b=[section(1,j/N)for j in range(N+1)]
        def lid(f,top):
            u,v=(a[-1],b[-1])if top else(a[0],b[0])
            x0,y0=between(u,v,f)
            zz=u[2]+(v[2]-u[2])*f
            crown=sin(pi*f)
            rock=.14*field(x*.841,7*f)
            if top:
                return x0+crown*(topx-x),y0,zz+crown*(.34*min(2,half)+rock)
            soffit=step((bottom+2.)/5.)*crown
            return x0+rock*crown,y0,zz+(.22+.31*sin(x+.56)+rock)*soffit
        rings.append([a[0]]+[lid(j/H,False)for j in range(1,H)]+b+
                     [lid(1-j/H,True)for j in range(1,H)]+a[:0:-1])
    def light(i,j,p):
        occlusion=(1.-step((abs(p[0]-380505)-4.)/6.27))
        underside=(1.-step((p[2]-12.1)/4.94))
        return 1.-.193*occlusion*underside-(.151 if 0<=j<H else 0)
    stitch(m,rings,light,palette)
    # Make the replacement conditional upon this same landmark arriving
    # in the loaded pack. A partial or earlier pack leaves the DTM alone.
    m.mask(380504,80198,0,58,32,-1.,1.,SEACUT|TREE)
    # Store the small complete piers and the lintel separately for contact.
    for a,b in zip(knots,knots[1:]):
        x=(a[0]+b[0])*.5
        c,h,l,r=ramp(x,DOOR)
        m.mask(380000+x,80000+.5*(r+l),0,max(.43,abs(a[0]-b[0])+.11),r-l,min(a[1],b[1]),h+.18,SOLID)
    for k,p in enumerate([(481,196.25,1.24,3.8,1.93,1.57),(484.6,192.3,1.2,1.64,2,2.14),
                          (488.82,202.2,1.6,3.04,1.5,3.73),(493.88,201.17,.81,2,1.8,2.1),
                          (514.48,201.04,1.17,2.38,1.24,2.16),(518.61,192.3,.38,4.39,1.78,2.15),
                          (524.37,204.4,.73,2.81,1.24,1.91),(531.7,194.47,2.46,4.8,1.89,3.57)]):
        x,y,h,l,w,t=p
        knob(m,(380000+x,80000+y,h),(l,w,t),k,lod=FAR)
        m.mask(380000+x,80000+y,0,1.73*l,1.64*w,0,h+.72*t,SOLID)
def chalk_stack(m,base,profile,aperture=None,grass=True,bulge=.54,shape=0):
    """Build a chalk buttress from a set of E/S/N/crest sections.

    Stations in metres run from west to east. A short span may extend over
    a sea cave. The optional lip parameters are estimates for visual use.
    """
    x0,y0=base
    N=14;K=6;rows=[]
    def sample(s):
        y1,y2,h=ramp(s,profile)
        centre=.5*(y1+y2)
        r=.5*(y2-y1)
        gap=aperture is not None
        if gap:
            cx,half,hh=aperture
            a=abs(s-cx)/half
            opening=1.-step((a-.57)/.48)
            lower=-1.85+(hh+1.85)*math.sqrt(max(0,1-a*a))**.68
        else:
            opening=0
            lower=-1.85
        def wall(t,side):
            # Soft cap, near-vertical face and an eroded tide notch.
            z=lower+(h-lower)*t
            wet=step((3.8-z)/2.4)
            erosion=wet*step((z+.08)/1.06)
            slope=step((t-.8)/.2)
            coast=field((s-.13*z)*.91,side+.132*z)
            sway=field(.5*s+.024*z,side+.19*z)
            q=field(s*.25+.14*z,t*2.+shape)
            offset=(.46*coast+.23*sway+.31*q)*min(.9,r*.292)
            w=(1.-.039*t-.093*slope-.062*wet+bulge*.12*step(t))
            w-=.08*erosion
            y=centre+(r*w-.095*erosion)*side+offset
            dx=.173*sway-.125*coast+.07*q+.061*sin(.85*s-1.01*z)
            if aperture:
                dx+=opening*side*.638*(1.-t)
            dx+=.062*sin(.314*s+.49*y+.39*z)
            vert=.19*q+.13*coast+.14*sway
            return (x0+s+dx,y0+y,z+vert)
        a=[wall(j/N,-1)for j in range(N+1)]
        b=[wall(j/N,1)for j in range(N+1)]
        def lid(f,index):
            p=a[index];q=b[index]
            x,y=between(p,q,f)
            crown=sin(pi*f)
            z=p[2]+(q[2]-p[2])*f
            heath=field(s*.41,y*.47)
            top=crown*(.23*heath+.43+min(.95,.12*r)) if index else .2*crown*opening*heath
            return x,y,z+top
        return [a[0]]+[lid(k/K,0)for k in range(1,K)]+b+[lid(1.-k/K,-1)for k in range(1,K)]+a[:0:-1]
    sites=[]
    for a,b in zip(profile,profile[1:]):
        n=max(1,int(ceil(max(abs(a[0]-b[0])*.911,abs(a[2]-b[2])*.43,abs(a[1]-b[1])*.44))))
        if aperture and a[0]<aperture[0]+aperture[1] and b[0]>aperture[0]-aperture[1]:
            n=max(n,int(ceil((b[0]-a[0])/.35)))
        sites.extend(a[0]+(b[0]-a[0])*i/n for i in range(n))
    sites.append(profile[-1][0])
    for s in sites:rows.append(sample(s))
    def cap(p):
        x,y,z=p;u=x-x0
        return z-ramp(u,profile)[-1]+.227+.106*field(.298*x,.246*y)
    stitch(m,rows,lambda i,j,p:1. if j>=K else .58,lambda p:palette(p,True),True,FAR,True,cap if grass else None)
    for i,(a,b)in enumerate(zip(sites,sites[1:])):
        s=.5*(a+b);low,high,top=ramp(s,profile)
        if high<=low:continue
        floor=min(rows[i][0][2],rows[i+1][0][2])
        m.mask(x0+s,y0+.5*(low+high),0,b-a+.03,high-low,min(floor,top-.1),top+.46,SOLID)
def chalk(m):
    # OpenMap Local coastal outlines 1060589400, 2751803532 and
    # UKCEH surface crests. Keep the overhanging, turf-capped outer
    # pillar a different shape from the tapered Pinnacles further south.
    east=(405000,82000)
    m.mask(405544.,82535.,0,111,83,-1.,1.,SEACUT|TREE)
    chalk_stack(m,east,[
    (496.7,502,503,9.1),(498,502.4,507.3,14.1),(501,506,514,16.),
    (505,510.6,520.1,16.1),(508,512,525,17.6),(512,511.3,529,20.9),
    (515,510.8,528.8,21.25),(518,510.47,527,21.52),(521.5,509.29,526.9,21.7),
    (525.,506.,523.1,21.81),(528,503.6,519,22.4),(531.6,496,517,22.56),
    (534,495.,514.47,22.59),(538.3,497.,513.,22.1),(541.4,504.,510.,21.98),
    (542.1,506.4,508.6,20.94)],(518.8,3.,5.46))
    chalk_stack(m,east,[(511.6,522.,523.,19.8),(514.,519.,538.,18.8),
                         (516.,520.,545.,15.5),(518.1,521.,546.,14.3),
                         (520.8,524.,542.,13.4),(522.1,526.,532.,13.)])
    chalk_stack(m,east,[(519.6,541.,544.,8.5),(523.,540.,547.3,11.3),
    (528.,541.,548.3,14.4),(535.,543.,552.,15.3),(540.,544.,556.,18.7),
    (545.,545.,559.,19.5),(550.,545.,564.4,19.86),(554.,545.,567.,19.96),
    (557.,546.,568.,19.94),(560.,551.,567.,19.87),(563.6,555.3,564.5,19.34),
    (564.6,557.,561.9,17.6)],(532.,2.3,4.6))
    # Outer detached stack. A narrow wet foot with an almost square cap.
    chalk_stack(m,east,[(581.8,549.4,552.1,18.1),(582.9,547.,554.,18.6),
        (584.7,545.7,554.5,18.71),(587.2,545.,552.4,18.5),(589.35,545.8,549.,18.5),
        (589.67,546.1,547.5,18.3)],bulge=1.69)
    # Tiny blocks at high-water. Use darker flint where the crest is awash.
    for k,(x,y,a,b,h) in enumerate([(494.,502.,2.7,3.2,1.45),(502.,509.,4.,4.,1.1),
                         (511.,508.,2.9,3.2,.68),(514.,513.,3.6,3.4,.7),(524.,505.,2.7,2.47,1.02),
                         (543.,510.,3.,2.5,1.1),(570.,572.,2.85,2.43,2.78),(579.,549.,1.72,2.74,.97)]):
        knob(m,(x+east[0],y+east[1],.22),(a,b,h),k+4,palette,FAR,True)
    # Freshwater Bay. OSM ways 445480222, 445480224 and OS 36724413.
    # Crests from the 1 m national surface returns. Stag is much lower.
    w=(434000,85000)
    m.mask(434890.5,85538.5,0,25,19,-1,1,SEACUT|TREE)
    m.mask(434987.0,85533.,0,24,19,-1,1,SEACUT|TREE)
    chalk_stack(m,w,[(883.75,535.4,539.,6.67),(886.,534.9,540.,9.14),
       (888.8,534.37,541.64,11.56),(892.,534.6,542.7,11.8),(895.,535.1,542.6,9.69),
       (897.,536.,541.8,7.9),(898.,537.,539.,5.42)],grass=False,shape=1)
    chalk_stack(m,w,[(979.37,528.5,531.,7.6),(981.32,526.94,534.,10.56),
       (983.38,526.77,537.2,11.8),(985.,526.42,539.8,14.3),
       (987.77,526.31,539.15,16.78),(990.,527.,537.94,15.76),
       (992.,527.67,534.47,12.36),(994.,529.,532.33,8.8)],grass=False,shape=2)
def needles(m):
    # The earlier needles model and the new native survey overlap. Keep
    # its shoreline profiles and remove spikes inside those three stacks.
    for p,q,w in [((428941,84802),(429044,84834),33),
                  ((429067,84846),(429160,84865),29),
                  ((429240,84889),(429300,84905),25)]:
        m.segment(p,q,w,-1.,1.,SEACUT|TREE)
    m.mask(428949.,84809.,0,15.7,15.7,-1.,2.1,SOLID|TREE)
    m.mask(428949.,84809.,0,8.3,8.3,2.,22.2,SOLID)
    m.mask(428949.,84809.,0,13.,13.,22.,31.,SOLID)
    for i,line in enumerate([
        [(60,11,5.,2.),(77,16,11.,19.),(92,21,12.,24.),(105,25,13.,27.),
            (122,29,12.,26.),(137,33,12.,27.),(143,31,4.,8.)],
        [(172,47,5.,6.),(191,52,9.,23.),(205,53,11.,21.),(219,55,12.,28.),
            (240,60,11.,30.),(250,64,5.,8.)],
        [(345,92,5.,16.),(356,91,10.,26.),(369,94,11.,28.),(383,98,7.,25.),(397,104,5.,5.)]
    ]):
        for a,b in zip(line,line[1:]):
            m.segment((428900+a[0],84800+a[1]),(428900+b[0],84800+b[1]),(a[2]+b[2])*.5,-1,(a[3]+b[3])*.5,SOLID)
def build():
    m=Model();durdle(m);chalk(m);needles(m)
    m.save(OUT)
    print(verify(OUT/'Index.bin'))
if __name__=='__main__':build()
