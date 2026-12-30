"""Centre the measured section and recover an approximate continuous deck.

The mapping and survey are evidence, not as-built designs. Bridge tops may
include truss or pylon returns and bare-earth rasters may omit a deck. In
those cases the major models use hand-profiled spans, with lighter generic
crossings omitted where no plausible grade is supported. Everything is
static recreational scenery.
"""
from bisect import bisect_right
from functools import lru_cache
from scipy.ndimage import gaussian_filter1d,median_filter
from ..fabric import *
from ..members import beam
from ..land import block
from ...towns import crossing_catalogue as records

def clamp(x,a,b):return min(max(x,a),b)
def interp(d,x,y):
    j=min(len(x)-2,max(0,bisect_right(x,d)-1));q=(d-x[j])/(x[j+1]-x[j])
    return y[j]+q*(y[j+1]-y[j])
# Visual deck levels in local metres AOD fitted to spot readings. These
# smooth heavy-return and void zones on the 35 key profiles, independently
# of construction dimensions. The endpoint abutments continue into terrain.
CURVES={
'Conwy Railway Bridge':[(0,9.92),(.53,10.07),(1,9.95)],
'Conwy Suspension Bridge':[(0,8.87),(.52,8.91),(1,8.82)],
'Conwy Road Bridge':[(0,12.87),(.27,13.68),(.52,13.92),(.74,13.68),(1,12.8)],
'Glenfinnan Viaduct':[(0,40.38),(.52,44.35),(1,48.02)],
'Pontcysyllte Aqueduct':[(0, 94.68), (1, 94.71)],
'Severn Bridge':[(0, 34.32), (0.14, 41.0), (0.282, 47.38), (0.44, 50.44), (0.54, 51.28), (0.71, 50.2), (0.83, 47.3), (1, 39.75)],
'Prince of Wales Bridge':[(0, 17.27), (0.128, 29.1), (0.246, 38.31), (0.4, 46.33), (0.46, 49.15), (0.502, 50.25), (0.556, 49.31), (0.67, 44.3), (0.815, 35.94), (1, 18.9)],
'Humber Bridge':[(0, 26.8), (0.237, 39.65), (0.44, 49.0), (0.57, 50.2), (0.702, 48.1), (0.875, 39.83), (1, 36.6)],
'Clifton Suspension Bridge':[(0,80.15),(.49,82.35),(1,82.55)],
'Menai Bridge':[(0, 32.26), (0.07, 33.3), (0.21, 34.97), (0.41, 35.53), (0.55, 35.38), (0.72, 34.24), (1, 29.8)],
'Britannia Bridge':[(0, 42.86), (0.21, 43.17), (0.47, 43.22), (0.83, 43.01), (1, 42.89)],
'Forth Bridge':[(0,50.5),(.16,51.4),(.5,51.9),(.82,51.1),(1,49.8)],
'Forth Road Bridge':[(0,37.7),(.18,47.8),(.35,59.3),(.54,63.4),(.72,60.8),(.9,48.5),(1,40.)],
'Queensferry Crossing':[(0,39.7),(.24,48.5),(.36,55.),(.6,64.5),(.76,60.4),(.92,50.1),(1,42.)],
'Tay Bridge':[(0,27.45),(.15,27.6),(.46,25.9),(.81,12.3),(1,6.31)],
'Tamar Bridge':[(0,31.5),(.24,34.),(.51,35.),(.8,34.2),(1,31.4)],
'Royal Albert Bridge':[(0,28.5),(.36,30.95),(.64,30.92),(1,28.65)],
'Kessock Bridge':[(0,17.2),(.36,31.8),(.55,37.1),(.77,38.57),(1,35.8)],
'Ouse Valley Viaduct':[(0,65.45),(.56,66.2),(1,67.15)],
'Ribblehead Viaduct':[(0,312.35),(.46,311.4),(1,309.5)],
'Queen Elizabeth II Bridge':[(0, 14.3), (0.202, 35.2), (0.427, 57.0), (0.5, 61.76), (0.58, 54.37), (0.74, 37.15), (0.943, 12.32), (1, 5.59)],
'Silver Jubilee Bridge':[(0,19.8),(.24,30.),(.52,35.4),(.78,31.5),(1,19.85)],
'Tyne Bridge':[(0,20.95),(.3,28.1),(.56,30.37),(.74,29.),(1,23.32)],
'Gateshead Millennium Bridge':[(0,4.2),(.45,7.15),(1,4.5)],
'Tower Bridge':[(0,8.34),(.32,11.98),(.56,12.94),(.74,11.72),(1,6.82)],
'Royal Border Bridge':[(0,30.),(1,29.1)],
'Royal Tweed Bridge':[(0,14.6),(.5,17.3),(1,19.35)],
'Welland Viaduct':[(0,60.5),(.65,59.2),(1,58.7)],
'Cleddau Bridge':[(0,37.2),(.45,42.29),(1,42.5)],
'Kylesku Bridge':[(0,25.6),(1,27.1)],
'Avonmouth Bridge':[(0,18.45),(.41,37.75),(.58,40.),(.73,36.22),(1,18.)],
'Chirk Viaduct':[(0, 102.49), (1, 103.84)],
'Chirk Aqueduct':[(0, 94.52), (1, 94.63)],
'The Mersey Gateway':[(0, 32.41), (0.08, 33.42), (0.16, 32.8), (0.397, 28.67), (0.55, 26.23), (0.69, 24.04), (1, 18.75)],
'Gull Wing Bridge':[(0,3.77),(.41,12.55),(.56,13.05),(.67,12.4),(1,3.72)],
'Michaelson Road Bridge':[(0,9.9),(.5,12.8),(1,13.)],
'Carter Bridge':[(0,15.78),(.45,24.8),(.57,24.9),(1,16.04)]
}
WIDTH={'Pontcysyllte Aqueduct':4.11,'Royal Albert Bridge':6.7,'Forth Bridge':10.1,'Britannia Bridge':15.6,
       'Menai Bridge':11.8,'Tyne Bridge':19.7,'Tower Bridge':18.22,'Chirk Aqueduct':5.5,
       'Gateshead Millennium Bridge':7.7,'Queen Elizabeth II Bridge':18.85,'Gull Wing Bridge':16.2}
TRANSPORTERS={'Tees Transporter Bridge':52.,'Warrington Transporter Bridge':20.}
def centre(t,width):
    line=t.main_axis;length=line.length
    # Use the median transverse outline section to remove an offset
    # carriageway. Do not push an edge track onto an unrelated parallel span.
    orig=sh.get_coordinates(line)
    d=np.r_[0.,np.cumsum(np.linalg.norm(np.diff(orig,axis=0),axis=1))]
    take=np.r_[True,np.diff(d)>.03]
    orig=orig[take];d=d[take]
    if len(d)<2:return
    s=np.linspace(0,length,max(9,1+int(length/6.)))
    p=np.column_stack([np.interp(s,d,c)for c in orig.T])
    r=np.gradient(p,axis=0)
    normal=np.array([-r[:,1],r[:,0]]).T/np.maximum(.01,np.linalg.norm(r,axis=1)[:,None])
    if t.outline is not None and t.name not in ('Forth Bridge','Britannia Bridge','Tyne Bridge','Gateshead Millennium Bridge'):
        lines=sh.linestrings(np.stack((p-1.65*width*normal,p+1.65*width*normal),axis=1))
        q=sh.intersection(lines,t.outline)
        mid=sh.centroid(q);mid[sh.is_empty(mid)]=None
        off=np.column_stack([sh.get_x(mid),sh.get_y(mid)])-p
        z=(off*normal).sum(1)
        good=(np.abs(z)<width*.59)&(sh.length(q)>.55*width)&(sh.length(q)<width*1.57)
        if good.sum()>=max(4,len(z)*.31):
            dz=np.interp(s,s[good],z[good])
            smooth=gaussian_filter1d(median_filter(dz,5,mode='nearest'),2.2)
            p+=smooth[:,None]*normal
    # A path climbs out around the masonry buttresses on Tower Bridge.
    # Orient the roadway between the ends of the actual central road span.
    if t.name=='Tower Bridge':
        centre=np.array([533673.05,180265.15])
        u=np.array([-26.,-68.]);u/=np.linalg.norm(u)
        proj=(p-centre)@u
        p=centre+np.linspace(proj[0],proj[-1],len(s))[:,None]*u
    if t.name=='Menai Bridge':
        # The path doubles back slightly at an anchorage.
        p=np.linspace(p[1]-(p[3]-p[1])*.5,p[-1],len(p))
    if t.uid in ('w52472570','r7617388','w533189646'):
        # The mapped footpath sits to one side of the actual deck. Centre
        # all three on measured cross-sections of the distinct structures.
        q=np.linspace(orig[0],orig[-1],len(s))
        u=q[-1]-q[0];u/=np.linalg.norm(u)
        delta={'w52472570':2.81,'r7617388':-3.36,'w533189646':-2.75}[t.uid]
        p=q+np.array([-u[1],u[0]])*delta
    norm=np.linalg.norm(np.diff(p,axis=0),axis=1)
    if norm.min()<.2 or norm.max()>16.:return
    r=np.gradient(p,axis=0);unit=r/np.maximum(.03,np.linalg.norm(r,axis=1)[:,None])
    return s,p,unit

def grade(t,obs,major):
    s=np.array([f['station_m']for f in obs]);L=t.length_m
    z=np.array([f['deck_m'] for f in obs],float)
    truth=np.array([f['documentary_deck_m'] for f in obs],float)
    ground=np.array([f['ground_m'] for f in obs],float)
    if major and t.name in TRANSPORTERS:
        z[:]=TRANSPORTERS[t.name]
    elif major and t.name in CURVES:
        x,y=np.array(CURVES[t.name]).T
        z=gaussian_filter1d(np.interp(s,x*L,y),max(.7,len(s)*.021),mode='nearest')
    elif np.isfinite(truth).all():z=truth
    else:
        anchors=np.isfinite(z)
        if np.count_nonzero(anchors)<max(3,.24*len(z)):return
        valid=s[anchors]
        if (valid[-1]-valid[0])<.68*L:return
        z=np.interp(s,valid,z[anchors])
        w=min(11,len(s)//2*2-1)
        y=median_filter(z,size=max(3,w),mode='nearest')
        # Rail crossings rarely have enough vertical curvature to justify
        # following individual returns on the superstructure.
        if 'rail' in t.modes and 'road' not in t.modes:
            fit=np.polyfit(s,y,1)
            if abs(fit[0])>.045:return
            z=np.polyval(fit,s)
        else:z=gaussian_filter1d(y,2.8,mode='nearest')
        if min(z)<-.6 or np.max(abs(np.diff(z)/np.maximum(.1,np.diff(s))))>.118:return
        if np.isfinite(ground).sum()<.62*len(s):return
        delta=z-ground
        if np.nanmin(delta)<-6 or np.nanmax(delta)<4.2 or np.nanmax(delta)>83:return
    ok=np.isfinite(ground)
    if not ok.any():ground=z-4.
    else:ground=np.interp(s,s[ok],ground[ok])
    return z,ground

class Run:
    def __init__(self,t,db,major=False):
        self.ok=False
        self.major=major;self.t=t;self.id=t.uid;self.name=t.name
        self.W=clamp(WIDTH.get(t.name,t.width_m)if major else t.width_m,2.5,52.)
        if major and t.uid in ('w52472570','r7617388','w533189646'):
            self.W={'w52472570':6.37,'r7617388':11.56,'w533189646':12.2}[t.uid]
            if t.uid=='w533189646':self.name='Conwy Road Bridge'
        self.L=t.length_m
        self.rail='rail'in t.modes and 'road'not in t.modes
        self.walk='road' not in t.modes and not self.rail
        self.aqua=t.name and 'Aqueduct'in t.name or False
        self.style=t.design
        self.transporter=major and t.name in TRANSPORTERS
        self.lod=FAR if major else LOCAL
        self.deck=1.08 if self.rail else .68 if self.walk else min(2.28,self.W*.083+.41)
        self.under=0.
        align=centre(t,self.W)
        if not align:return
        samples=list(records.deck_profile(db,t.uid))
        if t.uid=='w533189646' and major:
            x,y=np.array(CURVES['Conwy Road Bridge']).T
            samples=[dict(station_m=i,deck_m=z,documentary_deck_m=z,ground_m=-1.)
                     for i,z in zip(np.linspace(0,self.L,21),np.interp(np.linspace(0,1,21),x,y))]
        if len(samples)<3:return
        g=grade(t,samples,major)
        if not g:return
        elev,ground=g
        s,p,u=align
        d=np.asarray([f['station_m']for f in samples])
        self.x,self.y=p.T.tolist()
        self.dx,self.dy=u.T.tolist()
        if t.name=='Royal Border Bridge' and major:
            # The rail way stops over the water. The deck outline continues
            # to its landfall another 65 m north-east.
            extra=np.linspace(0.,1.,12)[1:]
            start=p[-1,:].copy()
            finish=np.array([399354.,653359.])
            delta=finish-start
            p=np.vstack((p,start+extra[:,None]*delta))
            s=np.concatenate((s,s[-1]+extra*np.linalg.norm(delta)))
            u=np.vstack((u,np.tile(delta/np.linalg.norm(delta),(11,1))))
            self.x,self.y=p.T.tolist();self.dx,self.dy=u.T.tolist()
            self.L=float(s[-1])
        self.s=s.tolist()
        self.z=np.interp(s,d,elev).tolist();self.g=np.interp(s,d,ground).tolist()
        self.supports=list(records.support_observations(db,t.uid)) if major else []
        self.ok=True
    def level(self,t):return interp(t,self.s,self.z)
    def floor(self,t):return interp(t,self.s,self.g)
    def xy(self,t,v=0):
        j=min(len(self.s)-2,max(0,bisect_right(self.s,t)-1))
        f=(t-self.s[j])/(self.s[j+1]-self.s[j]);k=1.-f
        return k*(self.x[j]-self.dy[j]*v)+f*(self.x[j+1]-self.dy[j+1]*v),k*(self.y[j]+self.dx[j]*v)+f*(self.y[j+1]+self.dx[j+1]*v)
    def at(self,t,v,h):return z(self.xy(t,v),h)
    def pt(self,t,v=0.,dz=0.):return self.at(t,v,self.level(t)+dz)
    def bearing(self,t):return atan2(interp(t,self.s,self.dy),interp(t,self.s,self.dx))
    def row(self,k):
        return sorted(s['station_m'] for s in self.supports if s['support_kind']==k)
    def clear(self,s):
        return self.level(s)-self.floor(s)-self.deck
    def slab(self,m,s,width,depth,b,h,rgb,cap,lod=LOCAL,side=0.,tile=RENDER):
        p=self.xy(s,side);a=self.bearing(s)
        if h<b+.06:return
        low_box(m,quad(p,a,depth,width),b,h,rgb,cap,tile,ZINC,lod)
        m.mask(*p,a,depth,width,b,h,TREE|SOLID)
    def base(self,s):return min(self.floor(s)-3.8, -3. if self.floor(s)<5. else self.floor(s)-2.,self.level(s)-2.)
    def suppress(self,m,p,q,b,h,w):
        m.segment(p,q,w,b,h,TREE|SOLID|DECK)
        if self.major:m.segment(p,q,w+7.6,b,h,TREE)
