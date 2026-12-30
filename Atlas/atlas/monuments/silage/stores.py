"""Low-level farm detail. All secondary steelwork is in the local
or near draw ranges. The positions and number of stores are mapped.
"""
from .fit import *
from ..members import circle,beam,polar,band
from ..rail.structures import pad

SEAM=(109,115,111)
GREY=(130,136,135)
PALE=(177,182,176)
PIPE=(105,104,96)
SILVER=(155,157,155)
DARK=(62,62,59)
BLUE=(98,113,118)
MOSS=(108,111,98)
OLD=(140,129,111)
PLATE=(162,153,132)
RUBBER=(42,41,39)
GRASS=(119,112,72)
RUST=(121,93,72)

def bin_body(m,s,stats):
    c=s.x,s.y;h=s.height;low=s.low-.32
    a=s.a;r=.5*s.width
    rng=random.Random(s.key+932)
    grain=s.kind=='grain_silo'
    high=s.base+h
    base=s.base
    elevated=s.use and s.high-base<.62
    sides=12 if r<1.86 else 16 if r<3.17 else 20
    foot=base+min(1.66,h*.246) if elevated else low
    cap=(rng.uniform(.392,.739) if grain else rng.uniform(.055,.317))*r
    top=high-min(h*.32,cap)
    colour=rng.choice([SILVER,PALE,GREY,SEAM,PALE,BLUE,MOSS,OLD] if grain else [GREY,SEAM,DARK,MOSS,BLUE])
    lid=tone(colour,1.055)if rng.random()<.59 else rng.choice([MOSS,GREY,SEAM,PALE])
    angle=rng.random()*tau
    steel=tone(colour,.81)
    # A hopper sits on legs. The funnel actually narrows under the
    # cylinder, leaving a gap around the discharge pipe.
    shell=circle(c,r,sides,angle)
    if elevated:
        stats['raised_bins']+=1
        small=circle(c,.183*r,sides,angle)
        apex=max(base+.42,s.high+.17)
        for j,(p,q) in enumerate(zip(shell,shell[1:]+shell[:1])):
            m.face([z(small[j],apex),z(small[(j+1)%sides],apex),z(q,foot),z(p,foot)],
                   steel,ZINC,LOCAL,2.9)
        band(m,c,.181*r,apex-.282,.287,DARK,LOCAL,8,angle,RENDER)
        supports=6 if r>1.49 else 4
        legs=circle(c,r*.864,supports,angle)
        for i,p in enumerate(legs):
            beam(m,z(p,low),z(p,foot+.06),.139,steel,.154,LOCAL,cap=True)
            q=legs[(i+1)%supports]
            beam(m,z(p,base+.04),z(q,foot-.08),.075,steel,lod=CLOSE)
    else:
        band(m,c,r+.061,low,s.high-low+.151,OLD,LOCAL,sides,angle,RENDER)
    prev=rng.random()*4.23
    seams=rng.uniform(4.43,6.17)
    offset=rng.uniform(.1,.84)
    for i,(p,q) in enumerate(zip(shell,shell[1:]+shell[:1])):
        col=tone(colour,.956+.085*rng.random())
        if grain:
            # Horizontal rolled courses. Turn the sheet UVs ninety
            # degrees to keep the corrugations parallel to the eaves.
            v=prev+lens(p,q)
            m.face([z(p,foot),z(q,foot),z(q,top),z(p,top)],col,ZINC,LOCAL,
              uv=[(offset,prev/seams),(offset,v/seams),((top-foot)/seams+offset,v/seams),((top-foot)/seams+offset,prev/seams)],base=2)
            prev=v
        else:m.wall(p,q,foot,top,col,RENDER,LOCAL,5.)
        m.face([z(p,top),z(q,top),z(c,high)],tone(lid,.964+.069*rng.random()),ZINC,LOCAL,3.)
        if i%2==0 and grain and r>1.37:
            beam(m,z(p,top+.023),z(c,high+.04),.051,PALE,lod=CLOSE)
    # Flanged seams, fill neck, access ladder and a short service
    # pipe. Place on a common face within a cluster of tanks.
    n=min(8,max(2,round((top-max(base,foot))/1.294)))if grain else 2
    for i in range(n):
        level=max(foot,s.high+.148)+(top-max(foot,s.high+.148))*i/n
        band(m,c,r+.036,level,.067,steel,CLOSE,sides,angle)
    band(m,c,r+.047,top-.058,.129,tone(lid,1.119),CLOSE,sides,angle)
    if r>1.28 and h>3.26:
        small=.32 if grain else .248
        pts=circle(c,small,7,angle)
        band(m,c,small,high-small*.73,.163+small*.73,steel,CLOSE,7,angle)
        m.face([z(pt,high+.163)for pt in pts],tone(PALE,1.03),RENDER,CLOSE)
    if h>3.39 and (grain or rng.random()<.39):
        p=oriented(c,a+.5*tau*(s.key%2))
        y=r+.154
        for offset in (-.205,.205):
            loc=p(offset,y)
            beam(m,z(loc,low),z(loc,top+.374),.065,PALE,lod=CLOSE,cap=True)
            for dz in np.linspace(s.high+.32,top-.164,3):
                beam(m,z(p(offset,r-.098),dz),z(loc,dz),.06,SEAM,lod=CLOSE)
        # Rungs in cross-section keep both an edge and an upper surface
        # visible from the cockpit without using a box for each step.
        for i in range(min(50,int((top-base)/.317))):
            dz=base+.294+i*.317
            f=p(.222,y);g=p(-.222,y)
            m.wall(f,g,dz-.03,dz+.033,PALE,RENDER,CLOSE,ao=False)
            m.face([z(f,dz+.033),z(g,dz+.033),z(p(-.222,y-.062),dz+.033),z(p(.222,y-.062),dz+.033)],
                   SILVER,RENDER,CLOSE)
        stats['ladders']+=1
        if grain and rng.random()<.45:
            v=p(0,-r-.181)
            beam(m,z(v,low),z(v,top+.422),.17,PIPE,lod=CLOSE,sides=6)
            beam(m,z(v,top+.422),z(c,high+.402),.18,GREY,lod=CLOSE,sides=6)
            beam(m,z(c,high+.402),z(c,high+.129),.186,GREY,lod=CLOSE,sides=6)
            stats['augers']+=1
    # Separate the replacement test from collision detection. An
    # entirely enclosed plan gets a tiny centre mask. Nothing outside
    # the measured footprint can be erased by a tank.
    for u,v in s.suppress:m.mask(u,v,s.a,.17,.17,low,top,ROOF)
    # Three overlapping strips are a tighter contact envelope than
    # one square around the radius. Keep the ladder clear of the volume.
    p=oriented(c,a)
    for i in (-1,0,1):
        m.mask(*p(i*r*.645,0),a,.67*r,(1.92 if i==0 else 1.47)*r,low,
               high-.43*(high-top),SOLID|TREE)
def tyre(m,c,h,r):
    # A dark ring, with a lighter side wall toward the upper rim.
    # The cover beneath is visible through the centre.
    points=circle(c,r,8)
    inside=circle(c,r*.524,8)
    for i,(p,q)in enumerate(zip(points,points[1:]+points[:1])):
        m.face([z(p,h+.088),z(q,h+.088),z(inside[(i+1)%8],h+.098),z(inside[i],h+.098)],
               RUBBER,RENDER,CLOSE)
        m.wall(p,q,h-.10,h+.089,(34,33,34),RENDER,CLOSE,ao=False)

def clamp(m,s,stats):
    p=oriented((s.x,s.y),s.a)
    length=s.length;width=s.width
    left,right=-length*.5,length*.5
    rng=random.Random(s.key)
    colour=rng.choice([GREY,OLD,PLATE,(132,131,118),(136,139,128)])
    h=s.height
    def level(x):return s.base+x*s.grade
    def P(x,y,v):return z(p(x,y),level(x)+v)
    lanes=max(1,min(4,round(width/11.8)))
    w=width/lanes
    top=min(3.62,h*.878 if s.use else h)
    top=max(1.392,top)
    span=width*.5-.117
    low=s.low-1.32
    slope=abs(.48*length*s.grade)
    rise=min(.38,max(.104,s.high-s.base-slope+.106))
    # A chamfer at the mouth meets the approach yard. Extend the
    # underside down to grade and avoid a floating wedge on a slope.
    stop=left+min(1.24,.116*length)
    points=[P(stop,-span,rise),P(right,-span,rise),P(right,span,rise),P(stop,span,rise)]
    m.face(points,tone(colour,.795),RENDER,LOCAL,5.86)
    m.face([P(left,-span,-.32),P(stop,-span,rise),P(stop,span,rise),P(left,span,-.32)],
           tone(colour,.897),RENDER,LOCAL,5.86)
    # Separate concrete slabs with the occasional darker repair. Walls
    # reach below grade so the partial terrain does not reveal a hole.
    for i in range(lanes+1):
        v=span*(2*i/lanes-1)
        k=max(2,min(39,round(length/2.78)))
        for j in range(k):
            a=left+j*length/k;b=left+(j+1)*length/k
            for sign in (-1,1):
                x,y=(a,b)if sign<0 else(b,a)
                m.wall(p(x,v+sign*.104),p(y,v+sign*.104),low,(level(x)+top,level(y)+top),
                       tone(colour,.927+.132*rng.random()),RENDER,LOCAL,5.18)
            if j<k-1 and i in (0,lanes):
                q=p(b,v+(-.128 if i==0 else .128))
                beam(m,z(q,low),z(q,level(b)+top+.036),.119,SEAM,lod=CLOSE)
        m.face([P(left,v-.104,top),P(right,v-.104,top),P(right,v+.104,top),P(left,v+.104,top)],
               tone(colour,1.19),RENDER,LOCAL)
        for sign in (-1,1):
            x=left if sign<0 else right
            m.wall(p(x,v-sign*.104),p(x,v+sign*.104),low,level(x)+top,colour,RENDER,LOCAL)
        m.mask(*p(0,v),s.a,length,.24,low,max(level(left),level(right))+top,SOLID)
    m.wall(p(right,-span),p(right,span),low,level(right)+top,colour,RENDER,LOCAL)
    m.wall(p(right-.164,span),p(right-.164,-span),low,level(right)+top,tone(colour,.79),RENDER,LOCAL)
    m.face([P(right-.164,-span,top),P(right,-span,top),P(right,span,top),P(right-.164,span,top)],
           tone(colour,1.11),RENDER,LOCAL)
    m.mask(*p(right-.086,0),s.a,.192,width,low,level(right)+top,SOLID)
    m.mask(s.x,s.y,s.a,length,width,low,s.high+top,TREE)
    for u,v in s.suppress:m.mask(u,v,s.a,.15,.15,low,s.high+top,ROOF)
    for i in range(lanes):
        if not s.use or (i>0 and rng.random()<.24):continue
        shade=rng.choice([(44,51,44),(56,66,53),(59,62,61),(44,42,41),(60,65,58),(114,114,103)])
        a=left+length*rng.uniform(.11,.46)
        b=right-.28
        y=(i+.5)*2*span/lanes-span
        r=span/lanes-.172
        h=max(top*.78,s.height*rng.uniform(.921,1.025))
        side=min(top-.098,h*.788)
        n=max(3,round((b-a)/3.426))
        # Feed face at one end, used sheet rolled back over the crest.
        front=.38 if length<13 else .774
        # The upper edge of the cut must use the exact same vertices as
        # the cover. Course colours and uneven cuts suggest layers of chop.
        close=[(t*r,h+(side-h)*t*t)for t in (-1.,-.58,0.,.58,1.)]
        chop=tone(GRASS,rng.uniform(.883,1.045))
        slices=9
        old=[]
        for j in range(slices+1):
            wgt=j/slices
            row=[]
            for dist,high in close:
                u=a-front*(1-wgt)+rng.uniform(-.14,.093)*(1-wgt)
                v=-.85+(high+.85)*wgt+rng.uniform(-.092,.092)*(1-wgt)
                row.append(P(u,y+dist,v))
            if j:
                hue=tone(chop,rng.uniform(.906,1.098))
                for k in range(4):
                    shade0=tone(hue,rng.uniform(.93,1.064))
                    pts=[old[k+1],old[k],row[k],row[k+1]]
                    m.face(pts,shade0,FLINT,LOCAL,.957,[(t[1]*.89+t[0]*.68,t[2]*1.76) for t in pts])
            old=row
        for d in (-1,1):
            m.face([P(a-front-.14,y+d*r,-.88),P(a,y+d*r,-.88),P(a,y+d*r,side)],
                   chop,FLINT,LOCAL,.91)
        for j in range(n):
            u=a+(b-a)*j/n;v=a+(b-a)*(j+1)/n
            for sign in [-1,1]:
                for fraction in [0,.58]:
                    t=fraction;q=.58 if t==0 else 1
                    def pv(x,zeta):
                        return P(x,y+sign*r*zeta,h+(side-h)*zeta*zeta)
                    points=[pv(u,t),pv(v,t),pv(v,q),pv(u,q)]
                    if sign<0:points.reverse()
                    m.face(points,tone(shade,.895+.17*rng.random()),RENDER,LOCAL,4.05)
                m.wall(p(u,y+sign*r),p(v,y+sign*r),low,(level(u)+side,level(v)+side),chop,FLINT,LOCAL,.935)
            # Ballast follows each facet of the sheet. Keep the pieces to
            # the upper surface where their slope is low.
            for t in (-.36,0,.36):
                if not t and j%3==2:continue
                x=u+(v-u)*rng.uniform(.17,.85)
                rad=min(.378,r*.141)*rng.uniform(.78,1.14)
                tyre(m,p(x,y+t*r),level(x)+h+(side-h)*abs(t)*.58+.03,rad)
                stats['tyres']+=1
        for j in range(4):
            u,base=close[j];v,high=close[j+1]
            m.wall(p(b,y+u),p(b,y+v),low,(level(b)+base,level(b)+high),chop,FLINT,LOCAL,.96)
        m.mask(*p(.5*(a+b),y),s.a,b-a,2*r,low,max(level(a),level(b))+h,SOLID)
        stats['stacks']+=1
