"""Placement and construction of selected steeples.

Tower type and location on the building follow the evidence catalogue.
Measured peaks are constrained to the documented section of the plan.
The detail, projections and unmeasured heights are illustrative.
"""
from .churches import CHURCHES
from ..fabric import *
from shapely import affinity
from shapely.ops import nearest_points
from functools import lru_cache
# Original assignments and the corrected footprint evidence for Godshill
# and Charmouth are recorded under audit/. Always use the building itself.
DATA=CHURCHES
def limit(x,lo,hi):return min(hi,max(lo,x))
def placement(p,dims,record,obs,features):
    x,y,a,l,w=dims
    if cos(a)<0:a+=pi
    local=affinity.rotate(p,-a,(x,y),use_radians=True)
    west,south,east,north=local.bounds
    u,v=cos(a),sin(a)
    def place(s,b):return (x+u*(s-x)-v*(b-y),y+v*(s-x)+u*(b-y))
    def loc(q):return x+u*(q[0]-x)+v*(q[1]-y),y-v*(q[0]-x)+u*(q[1]-y)
    # A porch may extend several metres to the side of a nave. Pick
    # the centreline of the longest continuous east-west aisle.
    spans=[]
    for k in range(39):
        t=south+(k+.5)*(north-south)/39
        parts=sh.get_parts(local.intersection(sh.LineString([(west-1,t),(east+1,t)])))
        spans.append((max([0]+[q.length for q in parts]),t))
    top=max(z[0]for z in spans)
    clear=[b for a1,b in spans if a1>.82*top]
    spine=(min(clear)+max(clear))*.5 if clear else y
    pos=record['placement'];kind=record['tower_type']
    timber='timber'in (record['material']or'')
    square=limit(.151*l+.057*w,3.53,min(w*.84,10.81))
    if timber or kind in ('bellcote','cupola'):
        square=limit(square*.69,2.81,4.72)
    xx=west+.62*square;yy=spine
    if pos=='central':xx=x+.054*l
    if pos=='offset_south':xx=west+.31*l
    if 'south'in pos:yy=south+.61*square
    if 'north'in pos:yy=north-.61*square
    if kind=='bellcote':xx=west+1.13
    focus=(xx,yy)
    measured=0
    candidates=[]
    for e,n,angle,a0,b0,h0,sp in features:
        candidates.append((e,n,h0,a0,False))
    if obs and obs.get('raw_peak_e') and obs.get('raw_peak_n'):
        candidates.append((obs['raw_peak_e'],obs['raw_peak_n'],obs['raw_max_m'],square,True))
    if kind not in ('bellcote','cupola'):
        for e,n,peak,width,raw in candidates:
            cx,cy=loc((e,n))
            if abs(cx-focus[0])>max(4.5,.20*l) or abs(cy-focus[1])>max(4.7,.31*w):continue
            if not local.buffer(1.).covers(sh.Point(cx,cy)):continue
            if not 6.<peak<112.:continue
            if raw and obs and peak>max(obs['supported_top_m']*1.96,obs['p95_m']+18.):continue
            if peak<measured:continue
            measured=peak
            if not raw and not timber:square=limit(width,.78*square,1.2*square)
            factor=.37 if raw else .69
            xx=focus[0]+factor*(cx-focus[0]);yy=focus[1]+factor*(cy-focus[1])
    if pos=='west_end':
        yy=spine+.46*(yy-spine)
    core=local.buffer(-.34*square,quad_segs=1)
    if core.is_empty:core=local
    q=nearest_points(sh.Point(xx,yy),core)[1]
    r=limit(max(clear)-min(clear)+.68 if clear else w,4.,w)
    return (place(q.x,q.y),square,a,measured,place(x,spine),r)
def louvres(m,c,a,w,z1,z2,framecolour,pairs=1):
    corners=quad(c,a,w,w)
    for u,v in zip(corners,corners[1:]+corners[:1]):
        p,L=frame(u,v)
        for j in range(pairs):
            off=L*(.5+(j-(pairs-1)*.5)*.314)
            hw=.125*w if pairs==2 else .219*w
            m.wall(p(off-hw,-.037),p(off+hw,-.037),z1,z2,framecolour,FLINT,LOCAL,ao=False)
            m.wall(p(off-hw+.108,-.066),p(off+hw-.108,-.066),z1+.136,z2-.12,(46,44,41),BOARDS,LOCAL,ao=False)
            for i in range(6):
                h=z1+.17+(z2-z1-.42)*i/5
                m.wall(p(off-hw+.125,-.104),p(off+hw-.125,-.104),h,h+.119,(94,90,82),SHUTTER,CLOSE,ao=False)
def broach(m,c,a,w,base,h,stone=False,ribbed=False):
    # A square foot transitions to an octagon through four triangular
    # broaches. Both rings are solid, including the steep underside.
    col,tile=((176,162,133),FLINT) if stone else ((83,84,83),SLATE)
    b=quad(c,a,w,w)
    height=min((h-base)*.25,.35*w)
    octagon=[]
    for p,q in zip(b,b[1:]+b[:1]):
        octagon.extend([between(p,q,.293),between(p,q,.707)])
    zv=base+height
    apex=z(c,h)
    for i in range(4):
        u,v=octagon[2*i:2*i+2]
        m.face([z(b[i],base),z(b[(i+1)%4],base),z(v,zv),z(u,zv)],tone(col,.98),tile,FAR)
        m.face([z(b[i],base),z(u,zv),z(octagon[2*i-1],zv)],tone(col,.87),tile,FAR)
    for i,u in enumerate(octagon):
        v=octagon[(i+1)%8]
        m.face([z(u,zv),z(v,zv),apex],tone(col,1.07 if i%2 else .98),tile,FAR)
        if ribbed:
            p,q=between(c,u,1.015),between(c,u,1.068)
            m.face([z(p,zv),z(q,zv),apex],tone(col,1.21),tile,LOCAL)
        if w>3.7 and not stone:
            for f in (.14,.32,.57):
                p0,p1=between(c,u,1.-f),between(c,v,1.-f)
                p0,p1=between(c,p0,1.038),between(c,p1,1.038)
                zz=zv+f*(h-zv)
                m.wall(p0,p1,zz,zz+.049,LEAD,ZINC,CLOSE,ao=False)
    for i in range(7):
        w1=w*(1.-i/7)
        m.mask(*c,a,w1,w1,base+i*(h-base)/7,base+(i+1)*(h-base)/7,SOLID)
def faceclock(m,c,a,w,b):
    for i in range(4):
        def p(x,h):
            t=a+i*pi*.5
            return (c[0]+cos(t)*(w*.5+.201)-sin(t)*x,c[1]+sin(t)*(w*.5+.201)+cos(t)*x,b+h)
        for i1 in range(16):
            k=i1*pi/8;k1=k+pi/8
            r0=min(1.18,w*.154);r1=r0-.097
            m.face([p(0,0),p(r0*cos(k),r0*sin(k)),p(r0*cos(k1),r0*sin(k1))],(39,48,49),RENDER,LOCAL)
            m.face([p(r1*cos(k),r1*sin(k)),p(r0*cos(k),r0*sin(k)),p(r0*cos(k1),r0*sin(k1)),p(r1*cos(k1),r1*sin(k1))],
                   (203,169,78),RENDER,CLOSE)
def detail(m,t,p,dims,record,obs,features,colours,bottom,base,eave,ridge,peak):
    x,y,theta,l,w=dims
    c,s,a,measured,centre,span=placement(p,dims,record,obs,features)
    kind=record['tower_type'];material=(record['material']or'').lower()
    style=(record['roofline']or'').lower()
    stone,roof,tile,cover=colours
    if 'flint'in material:stone=(138,135,128);tile=FLINT
    elif 'sandstone'in material:stone=(160,130,117)
    elif 'cotswold'in material or 'limestone'in material or 'painswick'in material:stone=(183,169,140)
    elif 'wight'in material:stone=(176,163,136)
    elif 'rubble'in material:stone=(164,158,143)
    if 'slate'in material:roof=(89,90,88);cover=SLATE
    if 'tile'in material:roof=(139,92,72);cover=CLAY
    timber='timber'in material
    stoneSpire=('stone spire'in style+' '+material or 'ashlar spire' in material or 'limestone' in material)
    spire=kind in ('spire','broach_spire')or (kind=='crossing_tower'and 'and spire'in style)
    crenel='crenellated'in style or 'pinnacles'in style
    # Church roofs are the largest component, but the steeple still sets
    # the skyline. Keep the nave and the crossing on one physical model.
    if t.uid=='w611889680':ridge=8.16;eave=4.49
    if t.uid=='w612383559':ridge=8.31;eave=max(eave,4.9)
    if t.uid=='w138164896':measured=18.87;c=396041.6,82042.5;s=7.47
    assembly(m,p,base,bottom,base+eave,base+ridge,centre,a,max(span,w*.52),(stone,roof,tile,cover),FAR,True,True,True)
    m.mask(x,y,a,l+3.8,w+3.8,bottom,base+ridge,ROOF|PARISH)
    observed=measured
    if not observed and peak>ridge+2.6:observed=peak
    height=observed or min(29.,ridge*1.71+(.155*l if spire else .049*l))
    max_top=t.mapped_dimensions.get('height_m',0.)
    if max_top>0 and not measured and max_top>height:height=min(max_top,110.)
    height=max(height,ridge+(.94 if 'low against'in style else 2.64))
    cap=base+height
    if kind in ('bellcote','cupola'):
        # Keep a roof-borne belfry small. These are not full west towers.
        side=limit(s*.59,1.44,2.62)
        start=base+ridge-1.62
        top=base+ridge+limit(.6*side,1.5,2.14)
        if kind=='cupola':
            frustum(m,c,side*.71,start,top+.26,side*.65,ASHLAR,LEAD,FLINT,FAR,8,a)
            frustum(m,c,side*.82,top+.26,top+.88,side*.45,LEAD,LEAD,ZINC,FAR,12)
            frustum(m,c,side*.45,top+.88,top+1.58,.056,LEAD,None,ZINC,FAR,12)
        elif 'canopy'in style or 'bellcote'in style:
            side=max(side,1.74)
            for sg in (-1.,1.):
                v=(c[0]-.31*side*sin(a)*sg,c[1]+.31*side*cos(a)*sg)
                low_box(m,quad(v,a,.62,.34),start,top,stone,stone,tile,tile,FAR)
            frustum(m,c,.38,top-.91,top-.33,.18,(89,84,61),DARK,ZINC,CLOSE)
            frustum(m,c,side*.68,top-.12,top+.74,.042,stone,stone,tile,FAR,4,a+pi*.25)
        else:
            low_box(m,quad(c,a,side,side),start,top,(115,103,89),LEAD,BOARDS,ZINC,FAR)
            louvres(m,c,a,side,top-.96,top-.11,(164,151,127))
            frustum(m,c,side*.85,top-.136,top+1.45,.038,(81,83,85),None,SLATE,FAR,4,a+pi*.25)
        m.mask(*c,a,side,side,start,top+1.53,ALL)
        return
    if kind=='round':
        edge=limit(.57*height,ridge+.62,height-.96)
        frustum(m,c,s*.47,bottom,base+edge,s*.442,stone,LEAD,FLINT,FAR,17)
        frustum(m,c,s*.489,base+edge-.17,cap,.051,(81,86,90),None,SLATE,FAR,8,a)
        m.mask(*c,a,s*.93,s*.93,bottom,cap,ALL)
        return
    if spire and timber:
        top=min(cap-1.2,base+max(ridge+2.9,.563*height))
        frustum(m,c,s*.78,base+ridge-2.16,base+ridge-.16,s*.704,(85,82,78),LEAD,SLATE,FAR,4,a+pi/4)
        low_box(m,quad(c,a,s,s),base+ridge-1.06,top,(113,99,80),LEAD,SHIPLAP,SLATE,FAR)
        m.mask(*c,a,s,s,base+ridge-1.64,top,ALL)
        louvres(m,c,a,s,top-1.9,top-.36,(162,150,131),2)
        coping(m,quad(c,a,s+.34,s+.34),top-.22,.25,(84,77,66),LOCAL)
        broach(m,c,a,s*1.14,top-.08,cap)
        return
    high=cap if not spire else min(cap-1.75,base+max(ridge+1.43,.586*height))
    if 'squat'in style:high=max(high,cap-.85*s)
    if 'pyramidal'in style:high=cap-min(s*.47,3.44)
    tower(m,c,a,s,s,bottom,high,stone,tile,lod=FAR,rich=crenel,crenel=crenel)
    if 'clock'in style:faceclock(m,c,a,s,high-min(.41*height,s*.86))
    if 'pyramidal'in style:
        frustum(m,c,s*.734,high-.24,cap,.041,roof,None,cover,FAR,4,a+pi/4)
        m.mask(*c,a,s*.72,s*.72,high,cap,SOLID)
    if spire:
        broach(m,c,a,s*(.93 if kind=='broach_spire' else .759),high-.41,cap,stoneSpire,'ribbed'in style)
    if 'stair turret'in style:
        pos=quad(c,a,s*.95,s*.95)[-1]
        rad=limit(.17*s,.63,1.32)
        frustum(m,pos,rad,bottom,high+.61,rad,tone(stone,.91),LEAD,FLINT,LOCAL,8)
        if 'fleche'in style:
            frustum(m,pos,rad*1.12,high+.54,high+3.6,.051,DARK,None,SLATE,LOCAL,8)
        m.mask(*pos,a,1.97*rad,1.97*rad,bottom,high+.75,ALL)
