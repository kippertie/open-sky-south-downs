"""Ground-fitted entrances below huts on a sloping beach."""
from .survey import *
from ..rail.structures import oriented
from ..members import beam
import hashlib

def footprint_box(h):
    p=oriented((h.x,h.y),h.r)
    return sh.Polygon([p(i*h.l*.5,j*h.w*.5)for i,j in ((-1,-1),(1,-1),(1,1),(-1,1))])
class Flights:
    def __init__(self,huts,stats,cached):
        self.tree=sh.STRtree([footprint_box(h) for h in huts])
        self.treads=[];self.stats=stats
        # Probe forward down the bank in quarter-metre steps at either
        # side of the opening as well as on the centre line.
        self.profiles={}
        self.distance=np.arange(.235,2.84,.235)
        seq=[h for h in huts if h.raised]
        if not seq:return
        points=[]
        for h in seq:
            wall=oriented((h.x,h.y),h.r)
            u=min(h.l*.39,.819)
            points.extend([wall(q,-.5*h.w-d)for d in self.distance for q in (-u,0,u)])
        points=np.array(points)
        token=hashlib.sha256(points.tobytes()).hexdigest()
        path=SRC/'roofs/holiday/stepheights.npz'
        ready=False
        if cached and path.exists():
            with np.load(path)as f:
                if str(f['key'])==token:
                    samples=f['data'];ready=True
        if not ready:
            samples=evaluate(points)
            np.savez_compressed(path,key=token,data=samples)
        for h,rows in zip(seq,samples.reshape(len(seq),len(self.distance),3)):
            self.profiles[h.key]=rows
    def fit(self,h,p,offset,span):
        if h.key not in self.profiles:return
        data=self.profiles[h.key]
        front=-.5*h.w
        half=min(.618,span+.058,h.l*.5-abs(offset)-.064)
        if half<.32:return
        at=offset
        # Where a door is offset, weight its own side of the threshold.
        z0=data['z'][:,1].copy()
        if abs(at)>.22:z0=.34*z0+.66*data['z'][:,0 if at<0 else 2]
        rise=h.deck-z0
        safe=(np.all(data['pitch']>0,axis=1)&(np.ptp(data['z'],axis=1)<.59)&
              ~np.any(np.isin(route(data),[155,206,210,225,246])|(water(data)>0),axis=1))
        for i,distance in enumerate(self.distance):
            if not safe[i]:break
            steps=i+1
            if rise[i]<.333:return
            if rise[i]/(steps+1)>.216:continue
            if rise[i]/(steps+1)<.11:break
            end=front-distance
            if np.any(z0[:steps]>h.deck-rise[i]*np.arange(1,steps+1)/(steps+1)+.02):break
            box=sh.Polygon([p(at-half,end),p(at+half,end),p(at+half,front-.045),p(at-half,front-.045)])
            if len(self.tree.query(box,predicate='intersects')):break
            if any(box.intersects(b)for b in self.treads[-18:]):break
            self.treads.append(box)
            return distance,float(rise[i]),steps,half
    def add(self,m,h,p,at,span,wood,trim):
        seq=self.fit(h,p,at,span)
        if seq is None:return False
        run,rise,n,hw=seq
        dz=rise/(n+1)
        front=-h.w*.5;top=h.deck
        def q(i,v=0):return p(at+v,front-i*.235)
        for j in range(n):
            level=top-dz*(j+1)
            m.face([z(q(k,u),level)for k,u in ((j+1,-hw),(j+1,hw),(j,hw),(j,-hw))],
                   tone(wood,1.09 if j%2 else 1.19),BOARDS,CLOSE)
            m.wall(q(j+1,-hw),q(j+1,hw),level-.09,level,wood,BOARDS,CLOSE)
        for s in (-1,1):
            u=s*(hw-.065)
            beam(m,z(q(0,u),top-.134),z(q(n,u),top-rise+.038),.104,wood,.177,LOCAL,BOARDS)
            if n<4:continue
            b=hw*s
            # Rails meet the topmost tread and die into the corner post.
            a0=top-.06;b0=top-rise+.173
            for k,t in ((.22,a0),(n-.25,b0)):
                beam(m,z(q(k,b),t-.262),z(q(k,b),t+.669),.065,trim,lod=CLOSE,cap=True)
            beam(m,z(q(.22,b),a0+.677),z(q(n-.25,b),b0+.677),.087,trim,.081,CLOSE,cap=True)
        x,y=p(at,front-.5*run)
        m.mask(x,y,h.r,2*hw,run,top-rise-.12,top-.068,TREE|SOLID)
        self.stats['stair_flights']+=1;self.stats['treads']+=n
        return True
    def audit(self):
        if not self.treads:return
        i,j=sh.STRtree(self.treads).query(self.treads,predicate='intersects')
        self.stats['stair_contacts']=int((i<j).sum())
        if np.any(i<j):raise ValueError('crossing stair footprints')
