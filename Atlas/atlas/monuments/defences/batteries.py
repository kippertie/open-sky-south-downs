"""Artillery forts on the Dorset, Hampshire and Wight shore."""
from .curtains import *
GREY=(157,153,144)
GUN=(73,71,65)
CHALK=(210,209,199)
def gallery(m,p,h=10.0):
    # Raised gun ports, lintel and iron face on the seaward face. Keep the
    # divided treatment off the thin landward wall at the back of the court.
    coords=list(sh.orient_polygons(p.simplify(.74)).exterior.coords)
    phase=0.
    for a,b in zip(coords,coords[1:]):
        pt,l=frame(a,b)
        c=pt(.5*l);x=c[0]-431789;y=c[1]-89743
        facing=atan2((b[1]-a[1]),b[0]-a[0])
        if not ((x< -27 and y< -12 and cos(facing)>.12)or(x>18 and sin(facing)>.25)):continue
        band(m,pt(0,-.22),pt(l,-.22),(h-.69,)*2,(h-.28,)*2,.38,(188,182,166),STONE)
        band(m,pt(0,-.18),pt(l,-.18),(h-5.,)*2,(h-4.56,)*2,.38,(121,120,111),STONE)
        if l<3.8:continue
        num=max(1,round(l/9.2))
        for t in (np.arange(num)+.5)*l/num:
            if t<1.72 or l-t<1.72:continue
            # The shields occupy most of the height of each masonry bay.
            m.wall(pt(t-1.76,-.13),pt(t+1.76,-.13),h-4.51,h-.77,(99,97,88),RENDER,LOCAL,ao=False)
            m.wall(pt(t-1.04,-.17),pt(t+1.04,-.17),h-3.66,h-1.65,(51,51,46),RENDER,LOCAL,ao=False)
            m.wall(pt(t-.49,-.22),pt(t+.49,-.22),h-3.35,h-2.12,(30,29,26),TAR,LOCAL,ao=False)
            for s in (-1,1):
                band(m,pt(t+s*1.93-.17,-.14),pt(t+s*1.93+.17,-.14),(h-4.58,)*2,(h-.66,)*2,.32,STONE,STONE)
def searchlight(m,c,angle,h=13.25):
    low_box(m,quad(c,angle,6.43,4.61),8.16,h, (143,140,130),LEAD,lod=FAR)
    low_box(m,quad(c,angle,7.1,5.26),h-.2,h+.32,STONE,STONE,lod=FAR)
    for a,b in zip(quad(c,angle,6.66,4.84),quad(c,angle,6.66,4.84)[1:]):
        m.wall(between(a,b,.11),between(a,b,.89),h-1.32,h-.44,GUN,RENDER,LOCAL,ao=False)
    m.mask(*c,angle,6.61,4.72,8.,h+.34,ALL)
def lantern(m,c,z0,z1,r,grey=False):
    col=(106,109,100) if grey else CHALK
    frustum(m,c,r*1.16,z0,z1,r,col,LEAD,RENDER,FAR,16)
    frustum(m,c,r*1.21,z1-.32,z1+.09,r*1.22,col,STONE,RENDER,LOCAL,16)
    frustum(m,c,.73*r,z1+.04,z1+1.61,.73*r,(96,106,110),GUN,PANES,LOCAL,12)
    frustum(m,c,.82*r,z1+1.61,z1+2.32,.23,GUN,GUN,ZINC,LOCAL,12)
    for i in range(12):
        p=(c[0]+.77*r*cos(i*pi/6),c[1]+.77*r*sin(i*pi/6))
        beam(m,z(p,z1),z(p,z1+1.61),.092,IRON,lod=CLOSE)
    m.mask(*c,0,r*2.2,r*2.2,z0,z1+1.92,ALL)
def hurst(m,f,rows):
    p=next(polygons(rows[0]['geometry']))
    c=(431788.9,89743.3)
    # Restore the small open yard around the Tudor gun tower. The mapped
    # multipolygon already has the two large wing battery courtyards.
    for q in parts(p.difference(ring(c,15.32,28))):
        shell(m,f,q,GREY,'battery',False,3.4,11.4,6.7,9.83,LEAD,inner=(150,121,105))
        footprint_mask(m,f,q,2.24)
    gallery(m,p,9.82)
    for loop in p.interiors:
        for a,b in zip(loop.coords,loop.coords[1:]):
            if lens(a,b)<4.2:continue
            pt,L=frame(a,b)
            if abs(a[1]-89745)<5.:continue
            for s in np.arange(2.1,L-.94,7.1):
                aperture(m,pt,s,3.21,1.78,2.33,(156,127,104),True)
    for q in parts(p):
        # A single OS envelope or a long strip generated from the west
        # battery must not survive in the hollow interior.
        for ring0 in q.interiors:
            x,y,a,l,w=footprint(sh.Polygon(ring0));m.mask(x,y,a,l+8.,w+3.,-.3,19.,ROOF|TREE)
    gunnery=ring(c,10.83,12,pi/12)
    shell(m,f,gunnery,(179,166,143),'walk',False,4.,17.2,11.,14.64,LEAD)
    m.mask(*c,0.,21.,21.,-.4,15.21,ALL)
    rim=gunnery.difference(ring(c,9.82,12,pi/12))
    m.block(rim,14.41,15.47,(164,152,130),STONE,FLINT,FLINT,LOCAL)
    for ctr,r,h in [((431774.8,89725.9),7.43,12.54),((431768.5,89754.8),6.97,11.58),((431799.4,89758.2),5.63,10.7)]:
        roundel(m,f,ctr,r,h,(157,146,121),roofless=False,teeth=False)
    searchlight(m,(431619.1,89715.9),.071,17.96)
    searchlight(m,(431575.73,89724.4),-.47,13.2)
    searchlight(m,(431558.1,89735.9),-.85,13.26)
    searchlight(m,(431575.7,89765.3),-.31,13.75)
    # Small lanterns are indicative, using the high returns on the rear
    # of the west battery. The main Hurst High Light is generated separately.
    lantern(m,(431671.4,89743.6),7.73,12.42,1.98)
    lantern(m,(431681.1,89744.1),8.3,13.19,1.52,True)
    for x,y,r in [(431738.,89723.1,4.),(431680.,89719.,4.16),(431561.,89748.,3.19)]:
        shape=ring((x,y),r).difference(ring((x,y),r-.68))
        m.block(shape,9.41,10.57,COLD,STONE,FLINT,FLINT,LOCAL)
    return p
def tudor(m,f,rows,key):
    # Calshot has separately mapped heights. At Southsea preserve both
    # the open fort interior and the separate lighthouse.
    body=next(q for q in rows if q['structural_class']=='main_structure')['geometry']
    if key=='w10524564':
        c=(448875.6,102487.7);bottom=f.floor(c);d=bottom+5.0
        p=next(polygons(body));courtyard=ring(c,13.3,24)
        for q in parts(p.difference(courtyard)):
            shell(m,f,q,COLD,'walk',False,2.,8.,4.3,d,LEAD)
            footprint_mask(m,f,q,2.3)
        roundel(m,f,c,8.38,bottom+14.26,(165,156,140),roofless=False,teeth=True)
        p=next(polygons(next(q['geometry']for q in rows if q['uid']=='w731926573')))
        shell(m,f,p,ISLE,'shell',False,3.,14.,7.7,bottom+9.9,LEAD)
        footprint_mask(m,f,p,2.)
    else:
        for p in parts(body):
            base,roof=f.sample(p)
            top=float(np.percentile(roof,63)) if len(roof) else f.floor(p.centroid.coords[0])+6.28
            shell(m,f,p,tone(ISLE,.95),'walk',False,2.,11.6,6.8,None,LEAD,clip=(top-1.73,top+2.01))
            footprint_mask(m,f,p,2.,False)
            if key=='r16431':
                keep=next(polygons(next(q['geometry']for q in rows if q['uid']=='w732158684')))
                x,y,a,l,w=footprint(keep)
                t=f.floor((x,y))+11.1
                shell(m,f,keep,ISLE,'walk',True,2.,14.,8.5,t,LEAD)
                m.mask(x,y,a,l,w,t-15.,t+.54,ALL)
    return body

