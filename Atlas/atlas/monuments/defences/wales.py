"""Caernarfon's polygonal towers, measured bands and stair turrets."""
from .curtains import *

# Supported parapet heights in ODN. Stair and lookout tops are separate
# higher portions, not representative peaks for the whole of each tower.
HEIGHTS={
 'r14554487':29.62,'w1092715396':39.7,'w1092715399':25.12,'w296082908':27.64,
 'w407090454':42.4,'w407090456':43.23,'w407090458':43.37,'w407746556':42.03,
 'w407746562':34.2,'w407746567':36.82,'w407746570':38.61,'w407746575':37.71,
 'w407746580':25.84,'w407752286':37.5,'w407753393':27.2,'w70264987':29.16,
 'w70264988':26.65,'w70264993':25.42,'w70264994':24.73,'w70264998':24.36,
 'w70264999':32.11,'w70265000':30.82,'w70265003':30.51,'w70265008':20.04,
 'w70265011':23.57,'w70265016':26.23,'w70265020':22.93,'w70265021':30.81,
 'w70265022':31.16}
def caernarfon(m,f,rows):
    color=(164,155,136)
    fabric=sh.union_all([q['geometry']for q in rows])
    assert {q['uid'] for q in rows}==set(HEIGHTS)
    for q in rows:
        k=q['uid']
        for p in parts(q['geometry']):
            h=HEIGHTS[k]-.41
            pillar=h>33.
            wall=q['structural_class']=='wall'
            top_color=tone(color,.986+.06*stable(p.centroid.coords[0],6))
            first=min(f.floor(point)for point in p.exterior.coords)
            base=h-12.7 if pillar else first-4.2
            # Rounded outlines are scarce here. Keep the polygon corners
            # and the narrow alternating strip courses on the main faces.
            for r in (p.exterior,*p.interiors):
                course=0
                for a,b in zip(r.coords,r.coords[1:]):
                    if lens(a,b)<.09:continue
                    at,l=frame(a,b)
                    outer=r.is_ccw
                    col=top_color if outer else tone(top_color,.79)
                    m.wall(a,b,base,h,col,FLINT,FAR,5.1,course)
                    if outer:
                        h0=max(base,f.floor(at(l*.5)))
                        facade(m,a,b,h0,(h,h),col,'shell',course,False)
                        for k0 in (10.7,14.35,18.42,22.6,26.42,30.46):
                            if not h0+.74<k0<h-1.24:continue
                            m.wall(at(0,-.052),at(l,-.052),k0-.285,k0+.189,(126,99,83),FLINT,LOCAL,5.15,course,False)
                        band(m,at(0,-.116),at(l,-.116),(h-.76,)*2,(h-.28,)*2,.21,tone(col,.95),tone(col,1.14))
                        step=2.32
                        for d in np.arange((.82-course)%step,l-.14,step):
                            A=max(.01,d-.66);B=min(l-.01,d+.67)
                            if B-A>.53:
                                band(m,at(A),at(B),(h-.25,)*2,(h+1.01,)*2,.61,col,STONE)
                    course+=l
            m.plate(p,h,(153,145,130)if wall else LEAD,FLINT if wall else TAR,FAR)
            if not wall:
                outline=p.difference(p.buffer(-.69))
                m.block(outline,h-.13,h+.29,color,STONE,FLINT,FLINT,LOCAL)
                if p.area>80. and not p.interiors:
                    for t in parts(p.buffer(-1.23)):
                        m.plate(t,h+.026,(97,99,98),SLATE,LOCAL)
            if pillar:
                x,y,a,l,w=footprint(p)
                m.mask(x,y,a,l,w,base,h+1.06,ALL)
            elif wall:footprint_mask(m,f,p,1.73)
            else:
                x,y,a,l,w=footprint(p)
                if p.area>=l*w*.60:m.mask(x,y,a,l,w,base,h+.81,ALL)
                else:footprint_mask(m,f,p,1.96)
    return fabric

def clear_plan(m,p,extra=1.9,inc=4.):
    # Sample interior coverage, as the centroids of generated wings can
    # lie several metres from the edge of a wide surviving stone wall.
    g=p.buffer(extra+.29*inc,quad_segs=3)
    x,y,r,t=g.bounds
    for j in np.arange(y+.32*inc,t+.08*inc,inc):
        sec=sh.intersection(g,LineString([(x-1.,j),(r+1.,j)]))
        for s in sh.get_parts(sec):
            if s.length<.19:continue
            m.segment(s.coords[0],s.coords[-1],inc+.06,-12.,593.,ROOF|TREE)
def raglan(m,f,rows):
    # The ruined hexagonal keep has a broken side and an open interior
    # on a filled platform. Recover it independently of the lower returns.
    lo=supported(f,f.shapes,3.69,5.14,sigma=.45)
    hi=supported(f,f.shapes,4.12,10.27,sigma=.44)
    plan=sh.union_all(f.shapes)
    for q in lo:
        if q.area<3.77:continue
        shell(m,f,q,GRIT,'ruin',False,1.5,24.,7.24,clip=(58.,74.26))
        footprint_mask(m,f,q,1.65)
    for q in hi:
        if q.area<4.7:continue
        shell(m,f,q,tone(GRIT,1.036),'ruin',False,1.,28.,10.8)
        footprint_mask(m,f,q,1.24)
    area=sh.convex_hull(plan).buffer(.57,quad_segs=2)
    clear_plan(m,area)
    return plan

