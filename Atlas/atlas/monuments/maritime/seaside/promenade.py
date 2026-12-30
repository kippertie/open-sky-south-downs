"""Keep paths, rails and the pier road on the raised deck. Each cut uses
the real polygon. Do not span the water between neighbouring alignments.
"""
from .rides import *
from ..decks import blocks
from ..domain import line_parts
def plate(m,g,h,col,material=BOARDS):
    if g.area<.12:return
    for p in polygons(g):
        for q in blocks(p):
            if q.area>.12:m.plate(q,h,col,material,LOCAL,4.72)
def circuits(m,r,site,h,key):
    deck=r['geometry'].buffer(-.12)
    if deck.is_empty:return {}
    rail=road=walk=0
    for item in site:
        kind=item['kind'];tags=item['tags']
        if kind not in ('rail','road','walk'):continue
        for path in line_parts(item['geometry'].intersection(deck)):
            if path.length<2.:continue
            path=path.simplify(.105)
            if kind=='rail':
                try:gauge=float(tags.get('gauge','1435'))*.001
                except ValueError:gauge=1.435 if key=='ryde'else .914
                if not .37<=gauge<2.1:gauge=1.435
                rail+=round(path.length)
                swept=path.buffer(.5*gauge+.59,cap_style='flat').intersection(deck)
                if swept.area<.79:continue
                plate(m,swept,h+.107,(82,77,67),BOARDS)
                for side in [-.5*gauge,.5*gauge]:
                    axis=sh.offset_curve(path,side,quad_segs=3)
                    for line in line_parts(axis.intersection(deck)):
                        pts=sh.get_coordinates(line.segmentize(121))
                        for a,b in zip(pts,pts[1:]):
                            if lens(a,b)>.09:
                                beam(m,z(a,h+.255),z(b,h+.255),.121,(162,161,147),.155,LOCAL)
                # Group sleepers at distance. Leave delineated steel running
                # faces even as the transverse details fade.
                d=np.arange(.37,path.length-.07,.86)
                if not len(d):continue
                x=sh.get_coordinates(sh.line_interpolate_point(path,d-.08))
                y=sh.get_coordinates(sh.line_interpolate_point(path,d+.08))
                for p,q in zip(x,y):
                    if lens(p,q)<.012:continue
                    along,s=frame(p,q);w=.5*gauge+.347
                    a,b=along(.5*s,-w),along(.5*s,w)
                    if not (sh.contains_xy(deck,*a)and sh.contains_xy(deck,*b)):continue
                    pts=quad(between(a,b,.5),atan2(q[1]-p[1],q[0]-p[0]),.262,2*w)
                    m.face([z(pt,h+.157)for pt in pts],(128,117,93),BOARDS,CLOSE)
            elif kind=='road':
                width=5.73 if tags.get('highway')=='unclassified'else 4.54
                surface=path.buffer(.5*width,cap_style='flat').intersection(deck)
                timber=tags.get('surface')=='wood'
                plate(m,surface,h+.086,(119,112,101)if timber else(107,106,101),BOARDS if timber else TAR)
                if tags.get('highway')=='unclassified'and path.length>50:
                    d=np.arange(3.,path.length-2.,6.12)
                    xy=sh.get_coordinates(sh.line_interpolate_point(path,d))
                    yz=sh.get_coordinates(sh.line_interpolate_point(path,d+2.27))
                    for a,b in zip(xy,yz):
                        along,s=frame(a,b)
                        pts=[along(0,-.081),along(s,-.081),along(s,.081),along(0,.081)]
                        m.face([z(p,h+.13)for p in pts],BONE,RENDER,CLOSE)
                road+=round(path.length)
            elif path.length>5.:
                surface=path.buffer(1.03,cap_style='flat').intersection(deck)
                plate(m,surface,h+.044,(162,146,121),BOARDS)
                walk+=round(path.length)
    return dict(rail_m=rail,road_m=road,walk_m=walk)

def lamps(m,r,h,key):
    # Paired rail-mounted light standards reinforce perspective from the
    # air. Use a wider interval on the long railway and ferry structures.
    if key in ('fountain','saltburn','yarmouth_iow') or r['uid']=='w828500145':return 0
    steel=(43,86,90)if key not in ('brighton_palace','eastbourne','worthing')else BONE
    n=0
    for q in polygons(sh.orient_polygons(r['geometry'].simplify(.87))):
        if q.area<600:continue
        edge=q.exterior
        count=round(edge.length/(47 if key in ('ryde','hythe','southend')else 24))
        for j in range(count):
            t=edge.length*(j+.5)/count
            p=edge.interpolate(t-.25).coords[0];end=edge.interpolate(t+.25).coords[0]
            if lens(p,end)<.35:continue
            along,run=frame(p,end)
            pt=along(.5*run,.43)
            if not sh.contains_xy(q,*pt):continue
            z0=h+3.17
            pole(m,pt,.12,h,z0,steel,CLOSE)
            pole(m,pt,.27,h,h+.61,steel,CLOSE)
            frustum(m,pt,.185,z0-.11,z0+.33,.268,CREAM,BONE,RENDER,CLOSE,6)
            frustum(m,pt,.32,z0+.33,z0+.55,.062,steel,None,ZINC,CLOSE,6)
            n+=1
    return n
