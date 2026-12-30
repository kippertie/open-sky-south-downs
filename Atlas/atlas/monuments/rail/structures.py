"""Platform roofs, waiting rooms and elevated railway signal cabins.
Only geometry and material colours are exported. Station names, identities
and operating details of the railway remain outside the scenery files.
"""
from .platform import *
from ..model import *
from ..fabric import STONE as ASHLAR
from math import atan2,tau,floor

def oriented(c,a):
    u,v=cos(a),sin(a)
    return lambda x,y=0:(c[0]+x*u-y*v,c[1]+x*v+y*u)
def finish(v):
    q=v.feature.tags.get('roof:material','')
    if 'slate'in q:return (76,79,83),SLATE
    if 'tile'in q:return (138,88,68),CLAY
    if q=='glass':return (157,166,167),PANES
    return (139,142,138),ZINC

def pitched(m,p,low,high,width,height,rise,rgb,tile,trim,hip=0.,lod=LOCAL):
    w=width/2;ridge=height+rise
    h0,h1=low+hip,high-hip
    for sign in (-1,1):
        a,b=(low,high) if sign==-1 else (high,low)
        c,d=(h1,h0) if sign==-1 else (h0,h1)
        m.face([z(p(a,sign*w),height),z(p(b,sign*w),height),z(p(c),ridge),z(p(d),ridge)],rgb,tile,lod,3.11)
        m.wall(p(a,sign*w),p(b,sign*w),height-.18,height+.018,trim,RENDER,CLOSE)
        a=high if sign==1 else low
        edge=sign*w
        m.face([z(p(a,-edge),height),z(p(a,edge),height),z(p(a-sign*hip),ridge)],rgb if hip else trim,tile if hip else RENDER,lod,3.47)
        if not hip:
            for o in (-1.,1.):
                beam(m,z(p(a,edge*o),height),z(p(a),ridge),.127,trim,.168,CLOSE)
    beam(m,z(p(h0),ridge),z(p(h1),ridge),.14,tone(rgb,1.14),.147,CLOSE)
def window(m,p,a,y,l,sill,head,material,shade=(97,111,119),trim=CREAM,sign=1):
    left=a+l*.5*sign;right=a-l*.5*sign
    def face(y0,w,low,hi,rgb,mat):
        a,b=p(left+w*sign,y+sign*y0),p(right-w*sign,y+sign*y0)
        if mat in (CASEMENT,SASH,DOOR,ARCH):m.pane(a,b,low,hi,rgb,mat)
        else:m.wall(a,b,low,hi,rgb,mat,CLOSE,3.2)
    face(.082,.083,sill-.085,head+.085,trim,RENDER)
    face(.131,0.,sill,head,shade,material)
    if material!=DOOR:face(.167,.116,sill-.125,sill-.033,tone(trim,.857),RENDER)
def pad(m,p,a,b,l,w,z0,z1,c,top,side=RENDER,cap=RENDER,lod=CLOSE):
    pts=[p(a+x*.5*l,b+y*.5*w) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))]
    low_box(m,pts,z0,z1,c,top,side,cap,lod)

def signal(m,v,stats):
    x,y,a,l,w=v.shape
    if not 2.5<=l<=21. or not 1.83<w<=9.8:return False
    l=min(l,v.poly.area/w*1.29)
    if l<2.85:return False
    p=oriented((x,y),a)
    if v.track.distance(sh.Point(p(0,-.5*w)))<v.track.distance(sh.Point(p(0,.5*w))):
        a+=tau*.5;p=oriented((x,y),a)
    seed=key(v.feature)
    paint=primary(v.feature);pale=CREAM if v.heritage else (198,196,174)
    base=v.floor
    tag=v.feature.dimensions
    roof=max(4.2,min(10.8,tag.get('height_m',6.32+.17*(seed%6))))
    rise=min(1.57,roof*.207,.38*w)
    ceiling=base+roof-rise
    floor1=ceiling-min(2.47,roof*.385)
    # Brick locking room at ground level. Boarded operating floor and
    # broad runs of small panes just beneath the eaves on three sides.
    pad(m,p,0,0,l-.24,w-.21,v.lo-.66,floor1,BRICKWORK,None,BRICK,lod=LOCAL)
    pad(m,p,0,0,l+.145,w+.12,floor1-.17,floor1+.02,paint,None,lod=LOCAL)
    pad(m,p,0,0,l,w,floor1+.016,ceiling,pale,None,SHIPLAP,lod=LOCAL)
    high=ceiling-.249;low=max(high-1.46,floor1+.645)
    for wall,run,offset in ((p,l,w/2),(oriented((x,y),a+tau*.25),w,l/2),(oriented((x,y),a-tau*.25),w,l/2)):
        n=max(1,int(round(run/1.4)))
        step=(run-.42)/n
        m.wall(wall(.5*run-.095,offset+.046),wall(-.5*run+.095,offset+.046),low-.104,high+.132,paint,RENDER,LOCAL)
        for j in range(n):
            u=(j+.5-n*.5)*step
            window(m,wall,u,offset+.033,step-.105,low,high,CASEMENT,(92,110,114),pale)
    window(m,p,l*.28,-w*.5,.812,floor1+.01,ceiling-.235,DOOR,paint,pale,-1)
    if floor1>base+1.68:
        for s in (-.31,.31):
            window(m,p,s*l,.5*w-.098,.79,floor1-1.2,floor1-.39,CASEMENT,(74,83,79))
    hipped=v.feature.tags.get('roof:shape') in ('hipped','half-hipped') or not v.heritage and seed%4!=1
    shade=(80,84,87) if seed%4 else (124,84,68)
    pitched(m,p,-.5*l-.26,.5*l+.26,w+.51,ceiling+.119,rise,shade,SLATE if seed%4 else CLAY,pale,
        min(.34*l,.49*w) if hipped else 0.)
    # Rear access stair and external landing, conditional on clearance
    # from the nearest running line. Keep the tread count bounded.
    y1=-.5*w-.59
    if floor1>base+1.27 and v.track.distance(sh.LineString([p(-l*.5,y1),p(l*.5,y1)]))>2.47:
        u=.278*l;toe=max(u-4.96,-.5*l-.88)
        top=u-.49;steps=max(6,min(18,round((floor1-base)/.205)))
        pad(m,p,u,y1,1.15,1.02,floor1-.17,floor1,paint,tone(pale,.77))
        for j in range(steps):
            run=(top-toe)/steps;t=toe+run*j
            z1=base+(j+1)*(floor1-base)/steps
            m.face([z(p(t,y1-.428),z1),z(p(t+run,y1-.428),z1),
                    z(p(t+run,y1+.428),z1),z(p(t,y1+.428),z1)],tone(pale,.81),BOARDS,CLOSE)
        for side in (-.47,.47):
            edge=y1+side
            for r in (0.,.92):beam(m,z(p(toe,edge),base+r-.048),z(p(top,edge),floor1+r),.09,paint,.109,CLOSE)
        for t in (toe,top,u+.52):
            z0=base if t==toe else floor1
            beam(m,z(p(t,y1-.47),v.lo-.31),z(p(t,y1-.47),z0+.966),.085,paint,.092,CLOSE)
        beam(m,z(p(top,y1-.47),floor1+.92),z(p(u+.52,y1-.47),floor1+.92),.086,paint,.083,CLOSE)
    if v.heritage or seed%2==0:
        pad(m,p,.211*l,.19*w,.487,.56,ceiling-.05,base+roof+.62,BRICKWORK,STONE,BRICK)
    m.mask(x,y,a,l+.14,w+.14,v.lo-.62,base+roof,ALL)
    stats['signal_boxes']+=1
    return True

def shelter(m,v,stats):
    x,y,a,l,w=v.shape
    if min(l,w)<1.08 or v.poly.area<3. or l>26 or w>7.8:return False
    p=oriented((x,y),a)
    if v.track.distance(sh.Point(p(0,-w*.5)))<v.track.distance(sh.Point(p(0,w*.5))):
        a+=tau*.5;p=oriented((x,y),a)
    paint=primary(v.feature);lo=v.lo-.31
    b=v.floor+.87;top=max(v.hi+2.31,b+2.36)
    dark=(95,112,118)
    for sign in (-1.,1.):
        for back in (-.5,.5):
            q=p(sign*(l/2-.083),back*(w-.17))
            beam(m,z(q,lo),z(q,top),.12,paint,lod=LOCAL)
        m.wall(p(sign*l*.5,-sign*w*.5),p(sign*l*.5,sign*w*.5),lo,top,CREAM if v.heritage else dark,BOARDS if v.heritage else PANES,LOCAL)
    m.wall(p(-.5*l,-.5*w),p(.5*l,-.5*w),lo,top,dark,PANES,LOCAL)
    m.wall(p(.5*l,-.5*w+.039),p(-.5*l,-.5*w+.039),lo,top,dark,PANES,LOCAL)
    if v.heritage:
        pitched(m,p,-l*.5-.22,l*.5+.22,w+.34,top,.28*w,(92,91,85),SLATE,paint)
    else:
        pad(m,p,0,0,l+.17,w+.23,top-.08,top+.14,paint,(156,164,167),RENDER,ZINC,LOCAL)
    pad(m,p,0,-.143*w,.78*l,.458,b+.294,b+.443,(72,81,73),BOARD)
    m.mask(x,y,a,l,w,lo,top+.14,ALL)
    stats['shelters']+=1
    return True


def support(m,at,axis,z0,z1,tint,braces=False):
    q=oriented(at,axis)
    frustum(m,at,.146,z0,z1,.096,tint,None,RENDER,LOCAL,5)
    frustum(m,at,.199,z0,z0+.497,.186,tint,tone(tint,1.11),RENDER,CLOSE,6)
    if braces:
        for side in (-1,1):
            beam(m,z(q(0.),z1-.774),z(q(.87*side),z1-.085),.097,tint,.141,CLOSE)
            beam(m,z(q(0.),z1-.668),z(q(.00,side*.73),z1-.11),.085,tint,.129,CLOSE)

def awning(m,v,bays,stats,underside=None):
    x,y,a,l,w=v.shape
    if w<1.14 or l<2. or w>69 or l>481:return False
    f=v.feature;poly=v.poly
    modern=not v.heritage
    paint=primary(f) if not modern else (71,81,84)
    ledge=max(v.hi+.5,v.floor+1.05)
    b=ledge+min(9.3,max(2.64,f.dimensions.get('min_height_m',3.39 if modern else 3.08)))
    if underside is not None:b=underside
    h=b+.213
    # A mapped canopy can have central openings over stairs and tracks.
    # Triangulate the actual outline and its holes, including the underside.
    roof,tile=finish(v)
    for q in tri(poly):
        m.face([z(u,h)for u in q],roof,tile,LOCAL,max(3.8,l/122))
        m.face([z(u,b)for u in reversed(q)],tone(CREAM,.756),RENDER,CLOSE,max(4.5,l/122))
    for ring in [poly.exterior,*poly.interiors]:
        parts=list(ring.coords)
        for start,end in zip(parts,parts[1:]):
            m.wall(start,end,b-.23,h,paint,RENDER,LOCAL)
            m.wall(start,end,b-.084,b-.029,CREAM,RENDER,CLOSE)
    tread=7.64 if modern else 6.45
    n=ceil(l/tread)
    p=oriented((x,y),a)
    sites=[]
    for i in range(n):
        x0=l*((i+.5)/n-.5)
        across=sh.LineString([p(x0,-w),p(x0,w)])
        cut=sh.intersection(across,poly)
        for line in sh.get_parts(cut):
            if line.length<1.21 or line.geom_type!='LineString':continue
            a0,b0=list(line.coords)[0],list(line.coords)[-1]
            u,dist=frame(a0,b0)
            # Narrow oriented exclusions remove only the generated blocks
            # occupying the canopy stripe. The station remains separate.
            sample_point=between(a0,b0,.5)
            m.mask(*sample_point,a,l/n,dist,b-.28,h,ROOF|TREE)
            chosen=[]
            for frac in ((.21,.79,.5,.1,.9)if dist>=6.46 else (.5,.28,.72)):
                pos=u(dist*frac)
                if v.track.distance(sh.Point(pos))<1.925:continue
                if not len(bays.query(sh.Point(pos),predicate='dwithin',distance=.36)):continue
                if any(lens(old,pos)<3.3 for old in sites[-12:]):continue
                sites.append(pos);chosen.append(pos)
                support(m,pos,a,v.lo-.46,b+.01,paint,not modern)
                m.mask(*pos,a,.232,.232,v.lo-.46,b+.01,TREE|SOLID)
                if len(chosen)>=(2 if dist>6.45 else 1):break
            if chosen:
                beam(m,z(a0,b-.098),z(b0,b-.098),.198,paint,.25,CLOSE)
    if not sites:
        # Short offset awnings often cantilever off a wall but should have
        # a visible attachment at the back rather than a free-floating cap.
        for i in (-.27,.27):
            for j in (-.30,.30,.0):
                pos=p(l*i,w*j)
                if not poly.covers(sh.Point(pos)) or v.track.distance(sh.Point(pos))<2.06:continue
                support(m,pos,a,v.lo-.48,b+.07,paint,True)
                sites.append(pos);break
    stats['columns']+=len(sites)
    stats['canopies']+=1
    stats['canopies_unresolved']+=int(not sites)
    return True

def cross_roof(m,p,length,width,base,rise,shade,cover,trim):
    pitched(m,p,-length*.5,length*.5,width,base,rise,shade,cover,trim)

def corfe(m,v,stats):
    # In plan the booking hall shares its eastern edge with the platform.
    # The southern projecting house, hipped waiting room and timber canopy
    # follow the Historic England exterior description (entry 1140121).
    start=(396190.4,82080.6);end=(396206.,82059.8)
    p,length=frame(start,end);a=atan2(end[1]-start[1],end[0]-start[0])
    floor=v.floor+.66
    lo=v.lo-.82
    stone=(162,151,133);cap=(116,83,67);cream=(209,197,169);trim=(52,87,70)
    # Stone waiting rooms, central booking hall, then station master's house.
    def section(x0,x1,depth,back,eave,rise,hip=0.):
        c=p(.5*(x0+x1),back-depth*.5)
        pad(m,p,.5*(x0+x1),back-depth*.5,x1-x0,depth,lo,floor+eave,stone,None,FLINT,lod=LOCAL)
        m.mask(*c,a,x1-x0,depth,lo,floor+eave+rise,ALL)
        g=oriented(c,a)
        pitched(m,g,-.5*(x1-x0)-.17,.5*(x1-x0)+.17,depth+.49,floor+eave+.082,rise,cap,CLAY,stone,hip)
        for side in (-1.,1.):
            n=max(2,round((x1-x0)/2.31))
            for k in range(n):
                x=x0+(x1-x0)*(k+.5)/n
                door=(k==n//2 and (side>0 or 8<x0<18 or x0==8))
                y=back if side>0 else back-depth
                window(m,p,x,y,1.08 if not door else 1.29,floor+(.034 if door else .91),floor+2.62,
                      DOOR if door else SASH,trim if door else (111,119,118),cream,side)
                if eave>5:
                    window(m,p,x,y,1.19,floor+3.72,floor+5.36,SASH,(115,128,126),cream,side)
    section(0.,8.,6.96,-.09,3.31,1.86,2.56)
    section(8.,18.91,6.43,0.,4.32,2.45)
    section(18.91,26.06,7.57,0.,5.82,2.12,1.77)
    # The exposed gable and house return face a train from the south.
    # Leave a solid reveal at the junction with the cross wing.
    side=oriented(p(26.06,-3.785),a+tau*.25)
    for x0 in (-1.86,1.86):
        window(m,side,x0,0.,1.31,floor+.88,floor+2.58,SASH,(94,112,117),cream,-1)
        window(m,side,x0,0.,1.25,floor+3.76,floor+5.32,SASH,(97,111,112),cream,-1)
    pad(m,p,26.124,-3.785,.176,7.585,floor+3.06,floor+3.229,ASHLAR,ASHLAR,FLINT)
    north=oriented(p(0,-3.57),a+tau*.25)
    for d in (-1.6,1.6):window(m,north,d,0.,1.28,floor+.96,floor+2.55,SASH,(79,99,105),cream,1)
    # Projecting two-storey cross wing with a three-light rectangular bay.
    q=oriented(p(23.394,-6.57),a+tau*.25)
    pad(m,q,0.,0.,5.99,4.625,lo,floor+5.9,stone,None,FLINT,lod=LOCAL)
    cross_roof(m,q,6.48,5.031,floor+5.87,2.16,cap,CLAY,stone)
    m.mask(*p(23.394,-6.57),a,4.62,5.97,lo,floor+7.99,ALL)
    pad(m,p,23.39,-9.86,3.25,.81,lo,floor+2.96,stone,STONE,FLINT,SLATE,LOCAL)
    for t in (-1.,0.,1.):
        window(m,p,23.39+t,-10.265,.83,floor+.83,floor+2.35,SASH,sign=-1)
    window(m,p,23.39,-9.56,1.66,floor+3.83,floor+5.27,SASH,sign=-1)
    for x,y,height in ((7.74,-3.28,7.21),(17.62,-3.14,8.28),(21.,-4.23,9.17)):
        pad(m,p,x,y,1.04,.685,floor+3.45,floor+height,stone,stone,FLINT,FLINT,LOCAL)
        pad(m,p,x,y,1.219,.82,floor+height-.184,floor+height+.031,STONE,STONE,FLINT,FLINT,CLOSE)
        for d in (-.264,.264):frustum(m,p(x+d,y),.135,floor+height,floor+height+.462,.132,cap,cap,CLAY,CLOSE,6)
    # Four posts at the surveyed open front, with end fascias and brackets.
    x0,x1=-.12,20.47
    centre=p(.5*(x0+x1),1.783)
    roof=oriented(centre,a)
    h=floor+3.37
    span=x1-x0
    for i in range(4):
        x=x0+.846+i*(span-1.692)/3.
        post=p(x,3.098)
        support(m,post,a,lo,h,trim,True)
        beam(m,z(p(x,-.05),h-.098),z(p(x,3.69),h-.098),.121,cream,.23,LOCAL)
        m.mask(*post,a,.205,.205,lo,h,TREE|SOLID)
    pitched(m,roof,-span*.5,span*.5,3.98,h,.81,(112,113,107),ZINC,cream)
    # The generalised Ordnance Survey footprint includes the canopy in
    # the station building, extending beyond the station wall mask.
    m.mask(*centre,a,span,4.08,h-.27,h+.81,ROOF|TREE)
    m.mask(*p(1.86,2.21),a,6.95,4.7,h-.25,h+.8,ROOF|TREE)
    for y in (-.16,3.735):
        beam(m,z(p(x0,y),h-.105),z(p(x1,y),h-.105),.158,trim,.146,LOCAL)
    for j in range(39):
        x=x0+(j+.5)*span/39
        m.face([z(p(x+.258,3.806),h-.134),z(p(x-.258,3.806),h-.134),
                z(p(x-.197,3.806),h-.31),z(p(x+.197,3.806),h-.31)],cream,RENDER,CLOSE)
    # Waiting room on the other platform, with the short axis to track.
    wt=(396221.,82068.1);b=oriented(wt,a+tau*.5)
    pad(m,b,0,0,7.62,3.55,lo,floor+2.93,stone,None,FLINT,lod=LOCAL)
    pitched(m,b,-4.07,4.07,4.08,floor+2.99,1.33,cap,CLAY,cream)
    for i in range(3):
        window(m,b,2.27*(i-1),1.77,1.63,floor+.09 if i==1 else floor+.84,floor+2.56,
               DOOR if i==1 else SASH,trim if i==1 else (89,111,119),cream)
    for s in (-1.,1.):
        end=oriented(b(3.81*s),a+tau*.75)
        window(m,end,0.,0.,1.18,floor+1.005,floor+2.52,SASH,(96,116,121),cream,-s)
    m.mask(*wt,a,7.82,3.7,lo,floor+4.32,ALL)
    stats['corfe']+=1
    return True

