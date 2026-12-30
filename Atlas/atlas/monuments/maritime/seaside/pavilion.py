"""Pier-head pavilions, covered walks and arcades. A mapped outline
takes priority over a first-return cluster. On incompletely mapped decks
fill gaps from the local height trace, never from a regular row of stalls.
"""
from .rides import *
from .promenade import circuits, lamps
from ...fabric import assembly
from rasterio.features import shapes
from rasterio.transform import Affine
import cv2
LIGHT=(218,213,194);GREEN=(83,135,120);IRON=(67,80,83);ROOF=(128,139,138)
GLASS=(121,155,164);GILT=(190,141,63)
ACCENTS=(SEA,SCARLET,(76,109,127),(52,97,85),(136,64,61))
# Traditional painted ironwork, lead and copper rather than village slate.
PALETTES={
 'brighton_palace':(BONE,(99,128,122),SEA),'eastbourne':(CREAM,(105,117,126),GOLD),
 'worthing':((225,225,206),GREEN,(53,97,103)),'swanage':(BONE,(104,116,114),SEA),
 'hastings':((153,134,110),(125,116,101),(97,85,79)),
 'bognor_regis':((225,219,194),(144,99,78),SCARLET),
 'blackpool_north':(LIGHT,(120,129,133),SCARLET),
 'blackpool_central':((219,205,174),(154,131,106),SCARLET),
 'sandown':(BONE,(139,160,157),(79,143,150)),'ryde':(BONE,(116,134,137),NAVY),
 'bangor_garth':((226,224,212),(116,137,142),SEA),'llandudno':(BONE,(134,144,144),SEA),
 'yarmouth_iow':(BONE,(98,114,118),(59,82,87)),'penarth':(LIGHT,GREEN,(41,94,83))}
def observations(grid,p):
    if grid is None:return np.empty((0,3))
    x,y,d=grid
    l,b,r,t=p.bounds
    l=max(x,floor(l));b=max(y,floor(b));r=min(x+d.shape[1],ceil(r));t=min(y+d.shape[0],ceil(t))
    if r<=l or t<=b:return np.empty((0,3))
    h=d[b-y:t-y,l-x:r-x]
    j,i=np.nonzero(np.isfinite(h))
    u=i+l+.5;v=j+b+.5
    a=sh.contains_xy(p,u,v)
    return np.column_stack((u[a],v[a],h[j[a],i[a]]))
def roofs(grid,g,top):
    if grid is None:return
    x,y,h=grid
    mask=((h>top+2.25)&(h<top+44.)).astype('u1')
    # Suppress single-width railings, light standards and sparse wires.
    sq=np.ones((3,3),'u1')
    mask=cv2.morphologyEx(mask,cv2.MORPH_OPEN,sq)
    mask=cv2.morphologyEx(mask,cv2.MORPH_CLOSE,sq)
    for feature,k in shapes(mask,mask=mask.astype(bool),transform=Affine(1,0,x,0,1,y)):
        q=sh.geometry.shape(feature)
        if q.area<19.:continue
        for roof in polygons(sh.make_valid(q).simplify(1.16).intersection(g)):
            if roof.area<18:continue
            # A flat roof on a long passage may be only four metres wide.
            # Regularise the contour when a rectangle captures the survey.
            r=roof.minimum_rotated_rectangle
            if roof.area>r.area*.856 and r.difference(g).area<.031*r.area:roof=r
            yield roof

def cupola(m,c,a,r,lo,roof,base,accent,key,lod):
    # A lantern on a curved lead or copper cap. Keep the eaves, lantern
    # and finial in the distant layer for the major seaside silhouettes.
    n=16 if r>4 else 10
    height=max(r*.57,roof-lo)
    spring=lo+.23*height
    frustum(m,c,r*.94,lo-.22,spring,r*.94,LIGHT,base,RENDER,lod,n,a)
    frustum(m,c,r,spring-.34,spring,r,tone(base,1.06),base,ZINC,lod,n,a)
    last=r
    for i in range(4):
        b=spring+height*.77*i/4;h=spring+height*.77*(i+1)/4
        next_r=r*sqrt(max(.043,1.-((i+1)/4)**2))
        frustum(m,c,last,b,h,next_r,tone(base,1.02-i*.034),base if i==3 else None,ZINC,lod,n,a)
        for j in range(0,n,2):
            x=cos(a+j*tau/n);y=sin(a+j*tau/n)
            beam(m,(c[0]+last*x,c[1]+last*y,b),(c[0]+next_r*x,c[1]+next_r*y,h),.092,tone(base,1.22),lod=CLOSE)
        last=next_r
    h=lo+height
    frustum(m,c,r*.123,h,h+.28*r,r*.121,LIGHT,accent,RENDER,LOCAL,8,a)
    frustum(m,c,r*.19,h+.28*r,h+.477*r,.085,accent,LIGHT,ZINC,LOCAL,8,a)
    pole(m,c,.108,h+.41*r,h+.79*r,accent,CLOSE)
    m.mask(*c,a,r*1.6,r*1.6,lo-.24,h+.33*r,SOLID)

def pavilion(m,p,base,grid,key,tags,identity,kind):
    p=sh.orient_polygons(p)
    x,y,a,l,w=footprint(p)
    centre=x,y
    if w<1.32 or l<2.06 or p.area<3.19 or l>327:return False
    seed=zlib.crc32(identity.encode())
    body,roof,accent=PALETTES.get(key,(LIGHT,ROOF,ACCENTS[seed%len(ACCENTS)]))
    body=tone(body,.953+.051*(seed%7)/6);roof=tone(roof,.92+.14*((seed>>4)%9)/8)
    points=observations(grid,p)
    points=points[(points[:,2]>base+1.68)&(points[:,2]<base+29.)]
    rise=(2.74 if w<4.5 or l<7.5 else 3.56 if w<10 else 5.43)
    peak=None
    if len(points)>max(7,p.area*.157):
        low,mid,high,maximum=np.quantile(points[:,2]-base,[.18,.5,.86,.981])
        rise=min(15.,max(2.47,float(high)))
        eave=max(2.14,min(rise,max(low-.26,rise-min(.312*w,3.92))))
        if maximum>high+1.65 and w>7:
            summit=points[points[:,2]-base>high+.97]
            u,v=np.median(summit[:,:2],axis=0)
            peak=(u,v,float(maximum))
    else:
        try:rise=max(rise,min(9.4,float(tags.get('height',0))))
        except ValueError:pass
        eave=rise-min(.19*w,.25*rise)
    scope=FAR if p.area>164 or rise>6.25 else LOCAL
    openwork=tags.get('building')=='roof'or kind=='shelter'
    kiosk=(key in ('bangor_garth','llandudno','yarmouth_iow','swanage') and l<12 and l/w<1.66)
    if kiosk or (tags.get('roof:shape')=='pyramidal'and l/w<1.4):
        r=.48*w
        eave=max(2.25,min(4.2,rise*.73))
        if not openwork:
            frustum(m,centre,r,base-.18,base+eave,r,body,roof,SHIPLAP,LOCAL,8,a)
        for j in range(8):
            def edge(i):return x+cos(a+tau*i/8)*r,y+sin(a+tau*i/8)*r
            point=edge(j);nextpoint=edge(j+1)
            pole(m,point,.136,base-.08,base+eave+.07,accent,LOCAL)
            if not openwork and lens(point,nextpoint)>.82:
                along,run=frame(point,nextpoint)
                m.pane(along(run*.14,-.091),along(run*.86,-.091),base+.81,base+eave-.27,BONE,CASEMENT,CLOSE)
        cap=base+max(eave+.83,rise)
        frustum(m,centre,r+.43,base+eave-.03,cap,.15,roof,accent,ZINC,LOCAL,8,a)
        pole(m,centre,.097,cap-.08,cap+1.45,accent,LOCAL)
        m.face([z(centre,cap+1.4),z((x+.81,y-.37),cap+1.22),z(centre,cap+1.02)],accent,RENDER,LOCAL)
        m.mask(*centre,a,1.76*r,1.76*r,base,cap,ALL)
        return True
    if openwork:
        # Keep light shelters open. A generic rectangular building here
        # would completely swallow the waiting area or the gangway.
        h=base+min(4.26,max(2.42,eave))
        m.block(p,h-.31,h+.197,accent,roof,RENDER,ZINC,LOCAL)
        for q in sh.get_coordinates(sh.segmentize(p.exterior,5.9))[:-1]:
            pole(m,q,.124,base,h-.04,body,CLOSE)
        m.mask(x,y,a,l,w,h-.36,h+.28,ALL)
        return True
    head=key=='brighton_palace'and abs(y-103396)<12 and 531320<x<531351 and w>25
    theatre=key=='eastbourne'and identity=='w177172792'
    ballroom=key=='brighton_palace'and abs(y-103714)<14 and l>64
    restaurant=key=='brighton_palace'and abs(y-103541)<8 and l>36
    worthing=key=='worthing' and p.area>1370 and y>102300
    if head:rise=eave=3.18
    if theatre:rise=8.59;eave=7.16
    if ballroom:rise=6.65;eave=4.51
    if restaurant:rise=4.18;eave=3.03
    if worthing:rise=7.2;eave=5.23
    simple=tags.get('roof:shape')=='flat' or rise-eave<.31 or key=='hastings'
    if simple:eave=rise
    cover=ZINC if key!='hastings'else BOARDS
    tile=SHIPLAP if key=='hastings'or w<5 else RENDER
    # Keep the southern band of window openings raised clear of the
    # deck edge. Use the measured footprint for the whole wall strip.
    assembly(m,p,base,base-.175,base+eave,base+rise,centre,a,w,(body,roof,tile,cover),scope,window=False)
    for first,last in zip(p.exterior.coords,list(p.exterior.coords)[1:]):
        if lens(first,last)<1.12:continue
        at,d=frame(first,last)
        bar=base+eave-.52
        m.wall(at(0,-.144),at(d,-.144),bar,bar+.31,accent,RENDER,LOCAL,ao=False)
        if d<1.8:continue
        bays=max(1,round(d/(2.24 if theatre else 2.74)));span=d/bays
        floors=2 if eave>6.78 else 1
        for i in range(bays):
            if d>8:
                pole(m,at((i+.08)*span,-.178),.136,base+.03,bar+.18,tone(body,1.07),CLOSE)
            for j in range(floors):
                width=span*(.845 if theatre else .735 if j==0 else .61)
                f=span*(i+.54)
                low=base+j*eave/floors+.66;high=base+(j+1)*eave/floors-.68
                arch=key in ('eastbourne','brighton_palace','blackpool_north','worthing')and d>9.5 and j==floors-1
                m.pane(at(f-width*.5,-.145),at(f+width*.5,-.145),low,high,
                       (179,201,198),ARCH if arch else PANES,LOCAL if p.area>300 else CLOSE)
                if j==0 and (theatre or ballroom or head):
                    m.wall(at(f-.5*width,-.179),at(f+.5*width,-.179),low-.23,low-.04,accent,RENDER,LOCAL)
        if d>9.5:
            m.wall(at(.18,-.161),at(d-.18,-.161),base+.28,base+.53,accent,RENDER,CLOSE)
    ornate=key in ('brighton_palace','eastbourne','worthing','llandudno','blackpool_north')
    if theatre or head or restaurant or ballroom or worthing:
        principal(m,p,centre,a,l,w,base,roof,accent,head,theatre,restaurant,ballroom)
    elif ornate and p.area>353 and w>10:
        # Domes are fitted to a local high cluster. A long roof ridge on
        # its own does not qualify for a tower.
        if peak and peak[2]>rise+1.75:
            u,v,h=peak
            if not p.covers(sh.Point(u,v)):u,v=x,y
            r=min(.31*w,.203*l,max(2.49,(h-rise)*1.07))
            cupola(m,(u,v),a,r,base+rise-.58,base+h,roof,GILT,key,FAR)
        if key in ('brighton_palace','eastbourne')and w>15 and l>21:
            r=min(2.08,.094*w)
            for c in quad(centre,a,l-2*r-.92,w-2*r-.92):
                if not sh.contains_xy(p,*c):continue
                frustum(m,c,r,base+eave-.68,base+rise+.56,r*.87,LIGHT,roof,RENDER,LOCAL,8,a)
                cupola(m,c,a,r,base+rise+.17,base+rise+2.13,roof,GILT,key,LOCAL)
    return True

def fit(m,r,site,base,grid,key):
    deck=r['geometry']
    occupied,n=rides(m,site,base,grid,r['axis_rad'])
    built=[]
    # Use independent building outlines first. Some whole pier areas
    # are themselves tagged building=yes and must never become one roof.
    for item in sorted(site,key=lambda v:v['geometry'].area):
        if item['kind']not in ('shelter','building','dark_ride','lottery'):continue
        g=item['geometry'];tags=item['tags']
        if item['uid']==r['uid']or tags.get('man_made')=='pier'or g.area>deck.area*.97:continue
        if item['kind']=='shelter'and g.geom_type=='Point':
            g=sh.Polygon(quad(g.coords[0],r['axis_rad'],3.16,1.67))
        if g.area<3.19:continue
        cut=g.intersection(deck.buffer(.62)).difference(occupied)
        for p in polygons(cut.simplify(.174)):
            if p.area<3.19 or p.area<.27*g.area:continue
            if any(p.intersection(b).area>.36*p.area for b in built):continue
            if pavilion(m,p,base,grid,key,tags,item['uid'],item['kind']):built.append(p)
    count=len(built);survey=0
    if built:occupied=sh.union_all([occupied,*built])
    exclusion=occupied.buffer(1.12)
    for roof in roofs(grid,deck,base):
        for p in polygons(roof.difference(exclusion).simplify(.55)):
            if p.area<18.8 or p.area<.14*roof.area:continue
            identity=r['uid']+'-'+str(round(p.centroid.x))+'-'+str(round(p.centroid.y))
            if pavilion(m,p,base,grid,key,{},identity,'scan'):
                survey+=1
    routes=circuits(m,r,site,base,key)
    return dict(rides=n,mapped_halls=count,survey_halls=survey,lamps=lamps(m,r,base,key),**routes)

def shell(m,c,a,rx,ry,level,rings,col,trim,faces=18,beads=2):
    """Tapered shells with curved or faceted sides, on a measured plan."""
    u,v=cos(a),sin(a)
    def vertex(k,j):
        r,h=rings[j];t=k*tau/faces
        x,y=rx*r*cos(t),ry*r*sin(t)
        return c[0]+x*u-y*v,c[1]+x*v+y*u,level+h
    for j in range(1,len(rings)):
        for k in range(faces):
            A=vertex(k,j-1);B=vertex(k+1,j-1);C=vertex(k+1,j);D=vertex(k,j)
            m.face([A,B,C,D],tone(col,1.0 if k%2 else .951),ZINC,FAR,7.5)
            if beads and k%beads==0:
                beam(m,A,D,.109,trim,lod=LOCAL)
            if j==1:beam(m,A,B,.165,trim,lod=LOCAL)
    if rings[-1][0]>.01:
        for k in range(faces):
            m.face([z(c,level+rings[-1][1]),vertex(k,-1),vertex(k+1,-1)],col,ZINC,FAR)
    m.mask(*c,a,rx*1.78,ry*1.71,level+rings[0][1],level+rings[-1][1],SOLID)

def onion(m,c,a,r,b,metal):
    frustum(m,c,r*.81,b,b+r*.7,r*.81,LIGHT,metal,RENDER,FAR,10,a)
    shell(m,c,a,r,r,b,[(.77,r*.68),(.98,r*.97),(1.,r*1.32),(.73,r*1.71),(.31,r*1.99),(.08,2.33*r)],metal,GILT,12,3)
    pole(m,c,.121,b+2.16*r,b+2.99*r,GOLD)
    for h in [2.39,2.86]:
        frustum(m,c,.113,b+r*h,b+r*h+.16,.19,GOLD,GOLD,RENDER,LOCAL,6,a)

def principal(m,p,c,a,l,w,b,roof,accent,head,theatre,restaurant,ballroom):
    # The large roofs use different silhouettes. Principal dimensions are
    # fitted to height sections. Trims and finials are hand-interpreted.
    u,v=cos(a),sin(a)
    def at(x,y):return c[0]+x*u-y*v,c[1]+x*v+y*u
    if head:
        r=.47*min(l,w)
        shell(m,c,a,r,r,b,[(1.,2.92),(.963,4.11),(.834,5.87),(.647,7.17),(.428,7.93),(.178,8.35)],
              (152,178,174),LIGHT,24,2)
        frustum(m,c,2.72,b+8.22,b+8.79,2.45,LIGHT,roof,ZINC,FAR,12,a)
        for k in range(4):
            q=at(.411*l*(1 if k%2 else -1),.406*w*(1 if k<2 else -1))
            onion(m,q,a,1.95,b+2.62,(84,129,126))
    elif theatre:
        # The original camera obscura sits high over a broad zinc cap.
        d=(561961.8,98762.7)
        shell(m,d,a,min(16.8,l*.32),min(13.8,.461*w),b,[(1.,7.43),(.96,8.72),
              (.87,9.97),(.72,10.79),(.49,11.61),(.3,12.21)],(108,119,128),LIGHT,24,2)
        frustum(m,d,4.35,b+11.6,b+13.76,4.52,LIGHT,(92,102,113),RENDER,FAR,16,a)
        # Windows around the circular gallery below the cupola.
        for k in range(16):
            t=a+tau*k/16
            def pt(j):return d[0]+4.61*cos(t+tau*j/16),d[1]+4.61*sin(t+tau*j/16)
            m.pane(pt(.12),pt(.88),b+12.21,b+13.53,GLASS,CASEMENT,LOCAL)
        cupola(m,d,a,4.77,b+13.56,b+18.58,roof,GILT,'eastbourne',FAR)
        for x in (-1.,1.):
            for y in (-1.,1.):
                q=at((.5*l-3.54)*x,(.5*w-3.71)*y)
                if not sh.contains_xy(p,*q):continue
                frustum(m,q,1.87,b+6.86,b+8.33,1.87,BONE,roof,RENDER,LOCAL,8,a)
                cupola(m,q,a,1.99,b+8.08,b+10.1,roof,GILT,'eastbourne',LOCAL)
    elif ballroom or restaurant:
        # The lower neck pavilion has a six-faced central roof. The larger
        # shore-side hall changes profile in the middle of its long ridge.
        if restaurant:
            shell(m,c,a,.225*l,.386*w,b,[(1.,3.6),(.87,4.83),(.23,6.13),(.09,6.68)],roof,GILT,6,1)
            pole(m,c,.116,b+6.29,b+8.72,GILT)
        else:
            cupola(m,(531357.,103727.),a,7.75,b+5.92,b+9.58,roof,GILT,'brighton_palace',FAR)
            for x in (-1,1):
                for y in (-1,1):
                    q=at(x*(.5*l-3.4),y*(.5*w-2.68))
                    if sh.contains_xy(p,*q):onion(m,q,a,1.57,b+4.06,roof)
    else:
        # The landward hall at Worthing is wider than the pier itself.
        crown=(514967.,102343.)
        shell(m,crown,1.94,14.18,12.7,b,[(1.,6.37),(.971,8.81),(.822,10.37),(.67,11.91),(.45,12.76),(.239,13.11)],
              (110,144,136),BONE,20,2)
        frustum(m,crown,2.74,b+12.96,b+13.9,2.41,BONE,roof,RENDER,FAR,10,a)

