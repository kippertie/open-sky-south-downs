"""Booking halls, waiting rooms and station frontage in the mapped outline."""
from .structures import *
from ..fabric import assembly
from math import pi
def numeric(tags,k,default):
    try:return float(tags.get(k,''))
    except (TypeError,ValueError):return default

def shared_front(v,bays,covers):
    """A platform occupying the trackside edge of a booking hall usually
    indicates the canopy is included in the generalised outline. Keep a
    solid hall on the other side. Reject a small intersection of two
    rotated footprints or the whole concourse above a through line.
    """
    from copy import copy
    g=v.poly
    ids=bays.query(g,predicate='intersects')
    if not len(ids):return v,None
    platform=sh.union_all(bays.geometries[ids])
    roof=sh.intersection(g,platform)
    if not max(11.,g.area*.093)<roof.area<.525*g.area:return v,None
    if len(covers.query(roof,predicate='intersects')):return v,None
    largest=max(polygons(roof),key=lambda a:a.area)
    if not 10.<largest.area or largest.area<.827*roof.area:return v,None
    if largest.distance(v.track)>3.8:return v,None
    section=sh.simplify(largest,.109)
    if not section.area:return v,None
    x,y,r,l,w=footprint(section)
    if not 5.1<=l<=161 or not 1.65<=w<=10.75 or l<1.5*w:return v,None
    if section.area<l*w*.483:return v,None
    body=sh.difference(g,platform)
    if body.area<26:return v,None
    if body.geom_type!='Polygon':
        largest_body=max(polygons(body),key=lambda q:q.area)
        # Edge simplification can leave tiny disconnected wedges on the
        # track side of the platform, particularly at Alton.
        if body.area-largest_body.area>min(3.4,.018*body.area):return v,None
        body=largest_body
    if body.distance(v.track)<1.46:return v,None
    if body.distance(v.track)-v.poly.distance(v.track)<.57 and largest.area<45:return v,None
    body=body.simplify(.132)
    x1,y1,r1,l1,w1=footprint(body)
    if abs(cos(r-r1))<.88 or w1<3.1:return v,None
    a,b=copy(v),copy(v)
    a.poly=sh.orient_polygons(body);a.shape=(x1,y1,r1,l1,w1)
    b.poly=sh.orient_polygons(section);b.shape=(x,y,r,l,w)
    return a,b

def hall(m,v,bays,covers,stats):
    v,overhang=shared_front(v,bays,covers)
    x,y,a,l,w=v.shape
    f=v.feature
    if l<3.6 or l>184. or w<2.1 or w>35 or len(v.poly.interiors)>1 or v.poly.area>2400:return False
    # Very large central termini are often above active or underground
    # lines. Preserve their existing geometry rather than fill a train shed.
    if v.poly.length>464 or v.hi-v.lo>5.4:return False
    if v.poly.area<l*w*.4 or sh.intersection(v.poly,v.track).length>.61:return False
    if not len(bays.query(v.poly,predicate='dwithin',distance=11.)):return False
    uid=f.uid
    seed=key(f);tags=f.tags
    dark=(93,105,110);trim=primary(f)
    wall,tile=[((134,85,62),BRICK),((153,111,74),BRICK),((137,84,69),BRICK),((168,156,134),FLINT)][seed%4]
    slate=(78,81,86);cover=SLATE
    shade=CREAM
    red=tags.get('roof:material') in ('tile','tiles')or (seed%7==2 and 'roof:material'not in tags)
    if red:slate,cover=(129,74,53),CLAY
    surface=tags.get('building:material')
    if surface in ('stone','sandstone','limestone') or (not surface and (x<368000 or y>421000) and seed%3!=0):wall,tile=(154,146,129),FLINT
    if surface in ('render','concrete','plaster'):wall,tile=(178,171,153),RENDER
    if surface in ('wood','timber'):wall,tile=(172,163,138),BOARDS
    if surface in ('brick','red_brick'):wall,tile=(131,81,63),BRICK
    base=max(v.floor+.727,v.hi-.94)
    storeys=int(max(1,min(7,numeric(tags,'building:levels',2 if (seed%5==1 and w>7.5 and l>13.)else 1))))
    flat=tags.get('roof:shape')=='flat' or numeric(tags,'roof:levels',1)==0 or (w>19. and l>44.)
    # Some low lean-to outlines continue into a taller booking hall.
    rise=0 if flat else min(4.9,.32*w,3.16+.227*storeys)
    default=3.086*storeys+.646 if w>5.1 else 3.07
    eave=f.dimensions.get('height_m',default+rise)-rise
    if not 2.5<=eave<=25:eave=default
    if flat:slate,cover=(98,98,94),TAR
    if 'metal'==tags.get('roof:material'):slate,cover=(138,139,136),ZINC
    if uid in ('w380550521','w1452316839'):
        wall,tile=(145,108,82),BRICK
        trim=(38,67,88)
        if uid=='w380550521':flat=False;rise=1.22;cover=ZINC;slate=(112,117,121)
    if uid=='w500290396':wall,tile=(150,104,75),BRICK;shade=(214,207,174);trim=GREEN
    if w<4.8 and l>28 and w/l<.12:return False
    eve=base+eave
    assembly(m,v.poly,base,v.lo-.48,eve,eve+rise,(x,y),a,w,(wall,slate,tile,cover),lod=LOCAL,window=False)
    # Each door, sill and band follows its own segment of the facade.
    # Use a negative offset since exterior rings here are counterclockwise.
    outer=sh.orient_polygons(sh.simplify(v.poly,.213)).exterior
    segs=list(outer.coords)
    floor=eave/storeys
    for k,(i,j) in enumerate(zip(segs,segs[1:])):
        if lens(i,j)<1.43:continue
        p,S=frame(i,j)
        middle=sh.Point(p(.5*S,-.59))
        railway=len(bays.query(middle,predicate='dwithin',distance=1.47))>0
        m.wall(p(0,-.089),p(S,-.089),base-.71,base+.22,tone(wall,.73),tile,CLOSE)
        if flat:m.wall(i,j,eve-.33,eve+.051,shade,RENDER,LOCAL)
        else:m.wall(p(0.,-.14),p(S,-.14),eve-.207,eve-.056,trim,RENDER,CLOSE)
        if S<1.92:continue
        count=max(1,min(43,round(S/(2.735 if railway else 2.946))))
        for row in range(storeys):
            z0=base+row*floor
            if row:
                m.wall(p(0,-.107),p(S,-.107),z0-.135,z0+.06,shade,RENDER,CLOSE)
            for r in range(count):
                c=(r+.5)*S/count
                door=row==0 and S>4.85 and (r==count//2 or(railway and count>6 and (r+1)%5==0))
                if not door and count>9 and (r+k)%9==0 and row==0:continue
                f1=z0+min(floor-.41,2.58 if row==0 else 2.395)
                sill=z0+(.036 if door else min(floor*.304,.927))
                typ=DOOR if door else (SASH if v.heritage or not flat else CASEMENT)
                if f1-sill<1.02:continue
                width=min(S/count*.662,1.577 if door or railway else 1.404)
                window(m,p,c,0.,width,sill,f1,typ,trim if door else dark,shade,-1)
                if door:
                    pad(m,p,c,-.276,width+.286,.556,base-.849,base+.027,tone(wall,.91),STONE,tile,FLINT,CLOSE)
                    if f1+.28<eve:pad(m,p,c,-.182,width+.39,.349,f1+.111,f1+.228,shade,STONE,RENDER,FLINT,CLOSE)
    # Chimney groups on traditional pitched roofs. Test the inset to keep
    # the stack inside the actual wall, including a cut-out or a notch.
    if not flat and rise>1.33 and (l<39 or v.heritage) and w<15.7:
        p=oriented((x,y),a)
        for x1 in ([-.276*l,.286*l] if l>13. else [.239*l]):
            c=p(x1,.08*w)
            if not v.poly.contains(sh.Point(c).buffer(.842)):continue
            h=eve+rise+.917
            pad(m,p,x1,.08*w,1.01,.721,eve,h,wall,wall,tile,tile,LOCAL)
            pad(m,p,x1,.08*w,1.18,.871,h-.199,h,shade,STONE,FLINT,FLINT,CLOSE)
            for dx in (-.237,.237):
                frustum(m,p(x1+dx,.08*w),.145,h,h+.456,.125,BRICKWORK,BRICKWORK,CLAY,CLOSE,6)
    if overhang:
        if awning(m,overhang,bays,stats,base+max(2.64,min(3.16,eave-.435))):
            stats['overhangs']+=1
    stats['station_buildings']+=1
    return True
