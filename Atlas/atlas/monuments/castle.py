"""Site survey of Corfe Castle. OSM supplies the wall runs and towers,
paired 1 m elevation and surface scans the stepped crowns. The keep has
a separate open, double-skinned model. Openings and flint work are
interpretations for low-level flying rather than an archaeological record.
"""
from .model import *
from .inspect_survey import rl
from ..towns.catalogue import connect,get,descendants
import random
import cv2
STONE=(168,161,144)
LIGHT=(194,185,164)
VOID=(67,63,55)
def at(x,y):return (395000+x,82000+y)
class Profile:
    def __init__(self):
        self.w,self.s=395720,81940
        self.g,self.d=rl(self.w,self.s,605,490)
        assert np.isfinite(self.g).all() and np.isfinite(self.d).all()
        self.high=cv2.dilate(self.d,None)
        self.blur=cv2.GaussianBlur(self.d,(3,3),.8)
    def sample(self,f,q):
        u,v=q[0]-self.w-.5,q[1]-self.s-.5
        x,y=int(u),int(v)
        a,b=u-x,v-y
        return (1-b)*((1-a)*f[y,x]+a*f[y,x+1])+b*((1-a)*f[y+1,x]+a*f[y+1,x+1])
    def floor(self,q):return self.sample(self.g,q)
    def peak(self,q):return self.sample(self.high,q)
def castle(m,db,terrain):
    rng=random.Random(14683)
    f=terrain.floor;peak=terrain.peak
    def block(p,lo,hi,col=STONE,lod=FAR):
        m.block(p,lo,hi,col,tone(col,1.08),FLINT,FLINT,lod)
    # Consider each measured cross-section of a wall. Splay the sides
    # independently at the top. Small broken steps, recesses, dislodged
    # stones and buttresses operate at the scale of the mapped lengths.
    def ribbon(a,b,w,heights=None,openings=(),lod=FAR,lean=0,seed=1):
        p,L=frame(a,b)
        start=0
        def head(t):
            if heights:return float(np.interp(t/L,*zip(*heights)))
            c=p(t);g=f(c)
            return float(max(g+.49,min(g+10,.74*peak(c)+.26*terrain.sample(terrain.blur,c))))
        def jamb(d):return min(f(p(d,-w*.55)),f(p(d,w*.55)))-2.15
        def colour():return tone(STONE,rng.uniform(.88,1.08))
        def cut(t,bottom,top,outside=1):
            x=p(t,-w/2);y=p(t,w/2)
            if outside<0:x,y=y,x
            m.wall(x,y,bottom,top,tone(colour(),.79),lod=lod,scale=3.7)
        def plain(start,end):
            if end<=start+.04:return
            n=max(1,int((end-start)/(1.22 if heights else 2.2)))
            old=None
            for j in range(n+1):
                t=start+(end-start)*j/n
                u=head(t)+(rng.uniform(-.56,.37)if j and j<n else 0.)
                btm=jamb(t)
                p0,p1=p(t,-w/2),p(t,w/2)
                delta=rng.uniform(-.11,.15)if j and j<n else 0
                l=p(t,-w/2+delta+lean);r=p(t,w/2-delta+lean)
                h=u+rng.uniform(-.15,.2)
                section=z(p0,btm),z(p1,btm),z(l,u),z(r,h)
                if old:
                    a0,a1,a2,a3=old;c0,c1,c2,c3=section
                    col=colour()
                    for vtx,col1 in (([a0,c0,c2,a2],col),([c1,a1,a3,c3],tone(col,.89))):
                        uv=[(direction/4.2,-q[2]/4.2) for direction,q in zip(
                            (prev,t,t,prev)if vtx[0]==a0 else(t,prev,prev,t),vtx)]
                        m.face(vtx,col1,FLINT,lod,uv=uv,base=2)
                    m.face([a2,c2,c3,a3],tone(col,1.11),FLINT,lod,3.5)
                    m.segment(a0,c0,w,min(a0[2],c0[2]),max(a2[2],c2[2]),ALL)
                    if rng.random()<.45:
                        # Angled cap stones, varying in depth and orientation.
                        m.face([a2,c2,c3,z(p((prev+t)*.5,lean),max(a2[2],c2[2])+.28)],tone(col,.86),FLINT,LOCAL)
                old=section;prev=t
        cut(0,jamb(0),head(0),-1)
        for t,r,h,top in openings:
            assert t-r>=start and t+r<=L
            plain(start,t-r)
            # A real opening with deep reveals, a lintel/arch underside
            # and splayed edge. No black or transparent window material.
            g0=min(jamb(t-r),jamb(t+r))
            if h>g0+.1:
                for side in (-1,1):
                    x,y=p(t-r,side*w/2),p(t+r,side*w/2)
                    if side>0:x,y=y,x
                    m.wall(x,y,g0,h,colour(),lod=lod)
                m.face([z(p(t+x,y),h)for x,y in ((-r,-w/2),(r,-w/2),(r,w/2),(-r,w/2))],LIGHT,FLINT,lod)
                m.segment(p(t-r),p(t+r),w,g0,h,ALL)
            cut(t-r,max(g0,h),top,1);cut(t+r,max(g0,h),top,-1)
            pp=None
            for a0 in np.linspace(0,np.pi,9):
                q=t-r*cos(a0);v=top+.94*r*sin(a0)
                a1,a2=p(q,-w*.5),p(q,w*.5)
                e=max(v+.31,head(q))
                if pp:
                    l,r0,lh,hi=pp
                    m.wall(l,a1,(lh,v),(hi,e),colour(),lod=lod,ao=False)
                    m.wall(a2,r0,(v,lh),(e,hi),colour(),lod=lod,ao=False)
                    m.face([z(l,lh),z(r0,lh),z(a2,v),z(a1,v)],tone(STONE,.48),FLINT,lod)
                    m.face([z(l,hi),z(a1,e),z(a2,e),z(r0,hi)],LIGHT,FLINT,lod)
                    for side in [-1,1]:
                        x,y=shift(l if side<0 else r0,(side*(b[1]-a[1])*(-.08)/L,side*(b[0]-a[0])*.08/L)),p(q,side*(w*.5+.08))
                        m.wall(x,y,(lh,v),(lh+.25,v+.25),tone(LIGHT,rng.uniform(.8,1.03)),lod=CLOSE,ao=False)
                pp=a1,a2,v,e
            m.segment(p(t-r),p(t+r),w,top+.35*r,max(head(t),top+1.3*r),ALL)
            start=t+r
        plain(start,L)
        cut(L,jamb(L),head(L),1)
    # Local offsets read against the survey. The south-west face of the keep
    # rises from a much lower terrace. The higher north face has separated
    # piers and the remaining part of the projecting stair chamber.
    ribbon(at(898.5,287.65),at(915.45,287.65),2.48,
           [(0,82.1),(.12,82.6),(.15,79.95),(.27,80.35),(.29,82.8),(.39,82.72),(.42,80.4),(.57,80.89),(.62,82.5),(.72,82.7),(.76,80),(.91,78.3),(1,73.2)],
           [(3.31,.57,72.6,74.9),(6.9,.66,71.1,74.35),(10.9,.61,72,74.46),(14.3,.8,68,71.18)])
    ribbon(at(898.94,286.8),at(898.94,292.6),2.14,
           [(0,79.55),(.21,82.5),(.68,82.44),(.73,80.22),(1,68.6)],[(2.08,.62,67.6,70.3)])
    ribbon(at(901.06,281.23),at(910.97,281.23),1.6,[(0,74.85),(.15,75.1),(.7,74.92),(.98,74.25),(1,73.2)],[(2.22,.8,64.35,66.75),(6.61,.85,64.4,66.8)])
    for x in [901.38,910.35]:
        ribbon(at(x,281.45),at(x,287.27),1.52,[(0,74.1),(.61,75.3),(1,78.1)],[(2.65,.55,68,70.12)])
        for y in [281.0,286.9]:
            p=sh.box(*at(x-.8,y-.93),*at(x+.93,y+.87))
            block(p,52.8,75.36 if y<285 else 78.63,tone(STONE,1.04),LOCAL)
    for x in (905.96,910.91,914.92):
        block(sh.box(*at(x-.61,285.62),*at(x+.46,287.82)),55,76.1 if x!=914.92 else 70.4,STONE,LOCAL)
    # The outer gate is pierced through to its approach. Two small flanking
    # round towers guard the timber bridge across the dry ditch.
    a,b=at(993.5,162.75),at(1007,171.15)
    p,L=frame(a,b);mid=.5*L
    ribbon(a,b,4.3,[(0,35.9),(.11,36.4),(.39,35.1),(.64,35.8),(.8,34.5),(1,34.9)],
           [(mid,1.38,26.1,32)])
    def tower(pos,r,lo,top,lod=FAR):
        xy=sh.Point(pos).buffer(r,quad_segs=5)
        for a1,b1 in zip(list(xy.exterior.coords)[1:],xy.exterior.coords):
            ab=between(a1,b1,.5)
            q1,q2=between(a1,pos,.32),between(b1,pos,.32)
            e=top+rng.uniform(-.21,.43)
            m.wall(a1,b1,lo,e,STONE,lod=lod)
            m.wall(q2,q1,lo,e,tone(STONE,.75),lod=lod)
            m.face([z(pt,e) for pt in (a1,b1,q2,q1)],LIGHT,FLINT,lod)
            m.segment(a1,b1,.65*r,lo,e,ALL)
    for u in (2.8,L-2.5):
        tower(p(u,-2.46),2.55,25.,36.32)
    m.mask(*p(mid),.55,L+1,8,26,37,ROOF|TREE)
    for o in (-1,1):
        x,y=p(mid+o*1.72,-.3),p(mid+o*1.72,-9.6)
        piece=sh.LineString((x,y)).buffer(.31,cap_style='flat')
        block(piece,21.,30.64,STONE,LOCAL)
        m.segment(x,y,.62,21.,30.64)
    m.face([z(p(mid+x,j),29.81)for x,j in ((-1.42,-9.6),(1.42,-9.6),(1.42,3.4),(-1.42,3.4))],(134,126,107),BOARDS,LOCAL)
    # Outer curtain and shattered corner towers. Sparse ramps are kept low
    # deliberately, following gaps in the lidar instead of closing the ring.
    for t in descendants(db,'w143114928'):
        key=t.uid[-3:]
        if key in ('450','366'):continue
        if t.kind=='wall':
            g=list(t.geometry.coords)
            for a,b in zip(g,g[1:]):
                if lens(a,b)<.17:continue
                w={'391':2.15,'405':1.74,'467':1.9,'409':1.74,'445':2.41,'436':1.94,'458':1.57}.get(key,1.35)
                ribbon(a,b,w,lod=FAR,lean=.45 if key in ('433','445')else 0.)
        else:
            for poly in polygons(t.geometry):
                pts=list(sh.orient_polygons(poly).exterior.coords)
                q=poly.centroid
                centre=(q.x,q.y)
                height=max(peak(a)for a in pts)
                for a,b in zip(pts,pts[1:]):
                    if lens(a,b)<.12:continue
                    slope=rng.uniform(-1.1,.43)
                    q1,q2=between(a,centre,.41),between(b,centre,.41)
                    ground=min(f(a),f(b),f(centre))-2.
                    h=max(ground+2,.36*height+.42*peak(a)+.22*peak(b)+slope)
                    m.wall(a,b,ground,h,tone(STONE,rng.uniform(.89,1.07)),lod=FAR)
                    m.wall(q2,q1,ground,h,tone(STONE,.7),lod=FAR)
                    m.face([z(pt,h)for pt in (a,b,q2,q1)],LIGHT,FLINT,FAR)
                    m.wall(q1,a,ground,h,tone(STONE,.8),lod=LOCAL)
                    m.wall(b,q2,ground,h,tone(STONE,.76),lod=LOCAL)
                    m.segment(a,b,2.,ground,h,ALL)
                m.mask(*footprint(poly),f(centre)-3,height,ROOF|TREE)
    # Additional broken curtain fragments lost where the eastern wall fell.
    for a,b in [((915.3,291.9),(914.7,298.3)),((937,307.4),(946.3,309)),((893.5,305.3),(894.5,297.2)),((954.,295.),(961.,295.5)),((910.,310.),(916.,326.)),((891.,278.7),(886.,274.6))]:
        ribbon(at(*a),at(*b),1.04,lod=LOCAL)
    m.mask(*at(905,287),0,29,19,49,84,ROOF|TREE)
if __name__=='__main__':
    model=Model()
    castle(model,connect(SRC/'towns/towns.sqlite3'),Profile())
    model.save(ROOT/'stage/Monuments')
