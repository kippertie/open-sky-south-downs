"""Mapped daymarks, mills and industrial structures seen from the air.

Banded masonry, steel frames, lantern glazing, caps and other secondary
fabric are interpretive. No light characteristics or navigation functions.
"""
from .fabric import *
from .members import beam,polar,rail,circle,band
try:
    from .daymarks import LIGHTS,MILLS
except ModuleNotFoundError as e:
    if not e.name.endswith('.daymarks'):raise
    LIGHTS={};MILLS={}
PAINT={'white':(235,234,224),'black':(48,50,52),'grey':(150,155,157),
       'buff':(194,177,145),'stone':STONE,'red':(194,54,44),'brick':(143,82,61),
       'green':(61,111,96),'blue':(60,89,122)}
def paint(key):return PAINT.get(key,WHITE)
def limit(v,a,b):return max(a,min(v,b))

def shaft_windows(m,c,r,R,b,h,n,orientation,levels,sides,step=1.,lod=CLOSE):
    # Follow the apothem of each bay instead of the outer radius.
    for i in range(n):
        a=orientation+(round(i*sides/n)+.5)*tau/sides
        for j in range(levels):
            v=.06+.79*j/max(1,levels-1)
            t=b+v*h
            w=limit(r*.21,.32,1.1)*step
            d=(r*(1-v)+R*v)*cos(pi/sides)+.08
            p=polar(c,a,d)
            m.pane(polar(p,a-pi*.5,w*.5),polar(p,a+pi*.5,w*.5),t,t+min(1.52,h*.13),
               (178,186,188),CASEMENT if j or i else DOOR,lod)
def lamp(m,c,a,r,b,h,lod,paint_body='white',stripes=(),paint_top='white',sides=16):
    lid=paint(paint_top);body=paint(paint_body)
    # Balcony and lantern heights are not proportional on low harbour lights.
    g=limit(h*.18,3.7,min(6.35,h*.48))
    f=b+h-g;rise=f-b
    R=r*limit(.93-.035*h/r,.60,.94)
    def radius(q):return r+(R-r)*q
    rows=[(0.,body)]
    for start,stop,key in sorted(stripes):
        rows.extend([(start,paint(key)),(stop,body)])
    rows.append((1.,body))
    for i,((q,col),(w,_)) in enumerate(zip(rows,rows[1:])):
        if w-q<=.0001:continue
        frustum(m,c,radius(q),b+q*rise-(1.4 if q<.001 else 0.),b+w*rise,radius(w),col,None,RENDER,lod,sides,a,ao=q<=.001)
    # Stone foot, lantern balcony with flaring corbels and a darker soffit.
    over=limit(r*.21,.39,1.02)
    frustum(m,c,r+.16,b-1.6,b+min(.94,.11*rise),r+.1,tone(body,.84),body,RENDER,LOCAL,sides,a)
    frustum(m,c,R,f-.11,f+.15*g,R+over,body,LEAD,RENDER,lod,sides,a,False)
    band(m,c,R+over+.03,f+.15*g-.15,.19,lid,LOCAL,sides,a)
    rail(m,c,R+over-.08,f+.15*g,.86,lid,sides,a,CLOSE)
    # Circular lantern inside the parapet even on a square tower.
    glass=limit(.75*R,.70,2.3)
    frustum(m,c,glass+.13,f+.14*g,f+.38*g,glass+.12,lid,lid,RENDER,lod,12,a,False)
    frustum(m,c,glass,f+.38*g,f+.75*g,glass,(75,105,119),None,ZINC,lod,12,a,False)
    for p in circle(c,glass+.012,12,a):
        beam(m,z(p,f+.38*g),z(p,f+.76*g),.095,lid,lod=LOCAL)
    frustum(m,c,glass+.21,f+.74*g,f+.91*g,glass*.49,lid,None,ZINC,lod,12,a,False)
    frustum(m,c,glass*.49,f+.91*g,b+h,.08,lid,lid,ZINC,lod,12,a,False)
    beam(m,z(c,b+h-.18),z(c,b+h+1.08),.085,DARK,lod=CLOSE,cap=True)
    shaft_windows(m,c,r,R,b,rise,2 if sides>5 else 4,a,max(1,int(rise/4.2)),sides)
    m.mask(*c,a,1.91*r,1.91*r,b-1.3,f,ALL|VERTICAL)
    m.mask(*c,a,1.9*(R+over),1.9*(R+over),f,f+.29*g,SOLID)
    m.mask(*c,a,2*glass,2*glass,f+.29*g,b+h,SOLID)
    return True

def catherines(m,c,a,r,b,h,lod):
    # Survey shows the shorter fog signal room about 4.7 m to the SSE.
    main=(449814.96,75334.13)
    near=(449817.05,75329.94)
    rot=a+pi/8
    white=PAINT['white']
    lamp(m,main,rot,3.48,b,h,lod,'white',(),'white',8)
    # Offset ashlar quoins on the octagonal shaft and two string courses.
    for i in range(8):
        f=rot+i*pi/4
        beam(m,z(polar(main,f,3.46),b+.12),z(polar(main,f,2.61),b+20.88),
             .23,white,.18,LOCAL,FLINT)
    for radius,h0 in ((3.43,5.12),(3.17,12.43)):
        band(m,main,radius,b+h0,.39,tone(white,.91),LOCAL,8,rot)
    frustum(m,near,2.67,b-1.65,b+12.05,2.37,white,LEAD,RENDER,lod,8,rot)
    frustum(m,near,2.37,b+11.84,b+12.51,2.76,white,LEAD,FLINT,lod,8,rot,False)
    shaft_windows(m,near,2.67,2.37,b,12.,3,rot,3,8)
    frustum(m,near,2.28,b+12.48,b+15.16,2.28,white,LEAD,RENDER,lod,8,rot)
    frustum(m,near,2.48,b+15.15,b+15.71,.16,white,white,ZINC,LOCAL,8,rot)
    for j in range(8):
        a0=rot+(j+.5)*pi/4
        p=polar(near,a0,2.14)
        m.pane(polar(p,a0-pi/2,.44),polar(p,a0+pi/2,.44),b+13.31,b+14.53,WHITE,SHUTTER,LOCAL)
    rail(m,near,2.64,b+12.45,.79,WHITE,8,rot)
    m.mask(*near,a,5.05,5.05,b-1.2,b+15.71,ALL|VERTICAL)
    return True

def arcade(m,c,r,b,t,a,lod):
    # Six stone piers and open arches on the Chesterton windmill.
    pts=circle(c,r*.882,6,a);col=(193,172,137)
    for p,q in zip(pts,pts[1:]+pts[:1]):
        low_box(m,quad(p,a,1.,1.),b-1.,t-.41,col,col,FLINT,FLINT,lod)
        low_box(m,quad(p,a,1.23,1.23),b-.28,b+.32,tone(col,.87),col,FLINT,FLINT,LOCAL)
        axis,L=frame(p,q)
        for j in range(10):
            u=pi*j/10;v=pi*(j+1)/10
            x=L*(.5-.41*cos(u));y=L*(.5-.41*cos(v))
            P=t-1.69+1.42*sin(u);Q=t-1.69+1.42*sin(v)
            m.wall(axis(x,-.44),axis(y,-.44),(P,Q),t+.07,col,FLINT,lod,ao=False)
            m.wall(axis(y,.44),axis(x,.44),(Q,P),t+.07,col,FLINT,LOCAL,ao=False)
            m.face([z(axis(x,.44),P),z(axis(y,.44),Q),z(axis(y,-.44),Q),z(axis(x,-.44),P)],tone(col,.64),FLINT,LOCAL)
    frustum(m,c,r*.1,t+.12,t,r,DARK,None,BOARDS,lod,12,a)
    return col

def sails(m,c,a,r,hub,reach,n,lod):
    axis=polar(c,a,r+.61)
    beam(m,z(c,hub),z(polar(axis,a,.23),hub),.44,DARK,lod=lod,cap=True,sides=8)
    for k in range(n):
        turn=k*tau/n+.69
        def pt(d,w=0.,advance=0.):
            v=d*cos(turn)-w*sin(turn)
            return z(polar(polar(axis,a,advance),a+pi*.5,v),hub+d*sin(turn)+w*cos(turn))
        col=(228,222,205)
        beam(m,pt(.03),pt(reach),.20,col,.19,lod,SHIPLAP,True,.62)
        width=min(1.55,reach*.158)
        for sign in (-.25,.75):
            beam(m,pt(.26*reach,width*sign),pt(reach,width*sign),.09,col,.11,LOCAL)
        for j in range(13):
            u=reach*(.26+.74*j/12)
            beam(m,pt(u,-.25*width),pt(u,.75*width),.074,col,lod=LOCAL if j%2==0 else CLOSE)
        # Narrow wooden shutters catch sunlight, leaving the frame open.
        for j in range(12):
            u=reach*(.26+.74*j/12)
            v=u+.022*reach
            m.face([pt(u,0.,.016),pt(v,0.,.016),pt(v,width*.72,.038),pt(u,width*.72,.038)],WHITE,BOARDS,CLOSE)
    m.mask(*axis,a,.6,reach*1.67,hub-reach*.83,hub+reach*.83,SOLID)

def mill(m,t,c,a,r,b,h,lod):
    info=MILLS.get(t.uid)
    if not info and (r>6.8 or r<1.85 or h>29 or h<4.2):return False
    _,key,kind,n=info or (None,'brick' if c[0]>410000 else 'stone','tower',0)
    if info:r=limit(r,2.1,6.0)
    col=paint(key)
    facing=3.69+((hashkey(t)>>11)%9)*.072
    sides=8 if kind=='smock' else 16
    material=BRICK if key=='brick' else FLINT if key=='stone' else SHIPLAP if kind!='tower' else RENDER
    neck=r*(.72 if kind!='smock' else .58)
    throat=b+.81*h
    if kind=='post':
        base=b+.29*h
        frustum(m,c,r,b-1.,base,r,(143,97,75),LEAD,BRICK,lod,12,a)
        low_box(m,quad(c,facing,1.75*r,r*1.37),base-.16,throat,col,LEAD,SHIPLAP,SLATE,lod)
        pts=quad(c,facing,1.8*r,r*1.48)
        p,q=(z(polar(c,facing+angle,r*.9),b+h)for angle in(pi,0))
        low,run=[z(i,throat)for i in pts[:2]],[z(i,throat)for i in pts[2:]]
        m.face([*low,q,p],LEAD,SLATE,lod);m.face([*run,p,q],LEAD,SLATE,lod)
        m.face([low[1],run[0],q],col,SHIPLAP,lod);m.face([run[1],low[0],p],col,SHIPLAP,lod)
        for i in (-1,1):
            p=polar(c,facing+i*pi*.5,r*.695)
            for j in (.42,.67):
                m.pane(polar(p,facing,.39*i),polar(p,facing,-.39*i),b+h*j,b+h*j+1.,WHITE,CASEMENT,LOCAL)
        neck=.925*r
    else:
        base=b-1.
        if t.uid=='w560090333':
            base=b+3.32
            col=arcade(m,c,r,b,base,a,lod)
        frustum(m,c,r,base,throat,neck,col,None,material,lod,sides,a)
        if kind=='smock':
            frustum(m,c,r+.07,b-1.2,b+.18*h,r*.93,(130,83,67),LEAD,BRICK,LOCAL,8,a)
            rail(m,c,r+.7,b+.29*h,.93,DARK,8,a)
            frustum(m,c,r+.88,b+.27*h,b+.29*h,r+.88,LEAD,DARK,BOARDS,LOCAL,8,a)
        frustum(m,c,neck+.24,throat-.14,throat+.095*h,neck*.85,DARK,None,ZINC,lod,sides,a)
        frustum(m,c,neck*.85,throat+.095*h,b+h,.16,DARK,DARK,ZINC,lod,sides,a,False)
        lower=max(base,b)
        shaft_windows(m,c,r,neck,lower,throat-lower,3,a,max(2,int(.25*(throat-lower))),sides)
    m.mask(*c,a,1.83*r,1.83*r,b-1.,b+h,ALL|VERTICAL)
    if n:
        sails(m,c,facing,neck+.15,b+.82*h,min(.79*h,r*3.4,13.),n,lod)
    return True

def cooling(m,c,a,r,b,h,lod):
    if r<9.5 or h<20 or r>1.35*h:return False
    s=20 if r>20 else 14
    # Continuous hyperboloid with darker inner faces and an open rim.
    def radius(u):return r*sqrt(.31+1.19*(u-.76)**2)
    ages=[(.095,.21,.80),(.21,.35,.86),(.35,.53,.92),(.53,.68,.99),
          (.68,.78,1.),(.78,.88,.957),(.88,.96,.919),(.96,1.,.84)]
    skin=(174,168,154)
    for lo,hi,q in ages:
        frustum(m,c,radius(lo),b+lo*h,b+hi*h,radius(hi),tone(skin,q),None,RENDER,lod,s,a,False)
        # Open top. A taper terminates in shadow, hiding the ground.
        if hi>.52:
            frustum(m,c,radius(hi)-.45,b+hi*h,b+lo*h,radius(lo)-.45,
                 tone(skin,.14+.39*hi),None,RENDER,lod,s,a,False)
    frustum(m,c,radius(.35),b+.31*h,b+.351*h,radius(.35)-.32,DARK,(38,40,37),TAR,lod,s,a,False)
    lip=radius(1)
    frustum(m,c,lip+.12,b+h, b+h+.14,lip-.48,skin,None,RENDER,lod,s,a,False)
    band(m,c,lip+.12,b+h-.68,.69,(135,131,123),LOCAL,s,a)
    # The cooling ring is carried off the ground by repeating V pairs.
    n=s*2
    frustum(m,c,r,b-1.,b+.031*h,r,skin,DARK,RENDER,lod,s,a)
    band(m,c,radius(.095)+.12,b+.095*h-.51,.72,(137,132,122),LOCAL,s,a)
    for i in range(n):
        p=z(polar(c,a+i*tau/n,r*.98),b+.025*h)
        for sign in (-1,1):
            q=z(polar(c,a+(i+sign*.5)*tau/n,radius(.095)),b+.098*h)
            beam(m,p,q,max(.47,r*.025),tone(skin,.76),lod=LOCAL)
    m.mask(*c,a,1.86*r,1.86*r,b-1.,b+.28*h,ALL|VERTICAL)
    m.mask(*c,a,1.34*r,1.34*r,b+.28*h,b+h,SOLID)
    return True

def tube(m,t,c,a,r,b,h,lod):
    k=t.kind
    top=b+h
    if r<.78 or h<2.95:return False
    steel=(158,164,161)
    sides=10 if r<8 else 16
    seed=hashkey(t)
    grey=tone(steel,.82+.042*(seed%8))
    if k=='cooling_tower':return cooling(m,c,a,r,b,h,lod)
    if k in ('storage_tank','gasometer','silo'):
        if h>68 or r>45 or h<.11*r:return False
        if k=='gasometer' and h>13. and r>7:
            cage=bool(t.tags.get('gasometer:type')in ('frame','framed','telescopic')or t.tags.get('historic'))
            if cage:
                for p in circle(c,r,sides,a):
                    beam(m,z(p,b-.6),z(p,top),.38,IRON,lod=lod,cap=True)
                for p,q in zip(circle(c,r,sides,a),circle(c,r,sides,a+tau/sides)):
                    n=max(2,int(h/6.1))
                    for j in range(n):
                        x=b+h*j/n;y=b+h*(j+1)/n
                        beam(m,z(p,y),z(q,y),.34,IRON,lod=lod)
                        beam(m,z(p,y),z(q,x),.17,LEAD,lod=LOCAL)
                        beam(m,z(p,x),z(q,y),.17,LEAD,lod=CLOSE)
                m.mask(*c,a,1.95*r,1.95*r,b-.6,top,ALL|VERTICAL)
                return True
        cone=min(r*.34,.18*h) if k=='silo' else min(.13*h,.085*r)
        throat=top-cone
        frustum(m,c,r,b-1.,throat,r,grey,None,RENDER,lod,sides,a)
        frustum(m,c,r+.14,throat,top,r*.23,tone(grey,.88),grey,ZINC,lod,sides,a,False)
        band(m,c,r+.085,throat-.25,.27,tone(grey,.72),LOCAL,sides,a)
        for j in range(1,min(5,int(h/3.4))):
            band(m,c,r+.04,b+j*(throat-b)/min(5,int(h/3.4)),.095,tone(grey,.7),CLOSE,sides,a)
        if r>6 and k!='silo':rail(m,c,r-.12,throat,.83,IRON,sides,a,CLOSE,.067,(1.,))
        p=polar(c,a,r+.17)
        beam(m,z(p,b-.37),z(p,throat+.31),.21,LEAD,.14,CLOSE,cap=True)
    elif k=='water_tower':
        if h>75. or h<5. or h<r*.89 or r>20.:return False
        # Avoid inventing exposed legs unless indicated by the mapping.
        brick=t.tags.get('building:material')=='brick'
        tank=top-min(.37*h,r*.86)
        if t.tags.get('tower:construction') in ('lattice','freestanding_lattice','truss'):
            for p in circle(c,r*.77,8,a):
                beam(m,z(p,b-1.),z(p,tank),limit(.18*r,.38,1.47),LEAD,lod=lod)
        else:
            neck=.87*r if brick else .49*r
            frustum(m,c,neck,b-1.,tank,neck,((136,84,68)if brick else grey),None,BRICK if brick else RENDER,lod,sides,a)
            shaft_windows(m,c,neck,neck,b,tank-b,3,a,max(1,int((tank-b)/4.5)),sides)
        apron=min(h*.09,r*.35)
        frustum(m,c,r*.58,tank-apron,tank,r,tone(grey,.73),None,RENDER,lod,sides,a,False)
        frustum(m,c,r,tank,top-.21,r+.12,grey,LEAD,RENDER,lod,sides,a,False)
        band(m,c,r+.14,top-.38,.44,LEAD,LOCAL,sides,a)
        rail(m,c,r-.13,top-.22,.79,DARK,sides,a,CLOSE,.07,(1.,))
    elif k in ('chimney','obelisk'):
        if h<r*3. or r>24:return False
        taper=.51 if k=='obelisk' else limit(1.03-h/(r*62.),.44,.91)
        s=4 if k=='obelisk' else sides
        tinge=(137,83,62) if h<60 and k=='chimney' and t.tags.get('material') not in ('concrete','steel') else (156,150,138)
        tile=BRICK if tinge[0]==137 else FLINT if k=='obelisk' else RENDER
        throat=top-(.93*r if k=='obelisk' else .42)
        frustum(m,c,r,b-1.,throat,r*taper,tinge,None,tile,lod,s,a)
        if k=='obelisk':
            frustum(m,c,r*taper,throat,top,.03,tinge,None,FLINT,lod,s,a,False)
            frustum(m,c,r*1.44,b-.72,b+min(2.,h*.13),r*1.44,tone(tinge,1.12),tinge,tile,LOCAL,s,a)
        else:
            frustum(m,c,r*taper+.19,throat-.37,top,r*taper+.18,tone(tinge,.74),(44,42,40),tile,lod,s,a)
            if h>60.:
                rail(m,c,r*taper+.31,top-.92,.92,LEAD,s,a,CLOSE)
                band(m,c,r*taper+.4,top-.99,.14,LEAD,LOCAL,s,a)
    elif k in ('tower','observation_tower'):
        if r>17. or h<r*1.35 or t.tags.get('tower:type')in('pole','mast','lighting','communication','electricity','power','watchtower'):return False
        col,roof,tile,cap=colours(t)
        observation=k=='observation_tower'
        room=top-min(4.,.17*h) if observation else top
        neck=r*.51 if observation else r
        frustum(m,c,neck,b-1.2,room,neck*.96,col,roof,tile,lod,sides,a)
        if observation:
            frustum(m,c,r,room-.14,top,r,GLASS,grey,PANES,lod,sides,a)
            band(m,c,r+.1,top-.21,.26,grey,LOCAL,sides,a)
            band(m,c,r+.1,room-.18,.32,DARK,LOCAL,sides,a)
        else:
            shaft_windows(m,c,r,neck*.96,b,h,3,a,min(8,max(1,int(h/4.5))),sides)
            band(m,c,r*.97,top-.65,.64,tone(col,.91),LOCAL,sides,a)
    else:return False
    m.mask(*c,a,1.86*r,1.86*r,b-1.,top,ALL|VERTICAL)
    return True

def render(m,t,c,a,r,b,h,lod):
    if t.kind=='lighthouse':
        _,_,col,bands,lid,sides=LIGHTS.get(t.uid,(None,None,'white',(),'white',16))
        if not t.uid in LIGHTS and (r>7.2 or (not t.footprint and not t.mapped_dimensions.get('height_m'))):return False
        if r>10 or h<3.6:return False
        from .lodges import quarters
        if t.uid in quarters:quarters[t.uid](m)
        if t.uid=='w1115212248':return catherines(m,c,a,r,b,h,lod)
        return lamp(m,c,a,r,b,h,lod,col,bands,lid,sides)
    if t.kind=='windmill':return mill(m,t,c,a,r,b,h,lod)
    return tube(m,t,c,a,r,b,h,lod)
