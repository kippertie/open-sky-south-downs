"""Panel and survey sampling for mapped architecture."""
from .model import *
from functools import lru_cache
from .. import terrain
from ..towns.catalogue import connect,connect_surveys,observation,descendants,get
def block(x,y):return floor((x-64000)/12000)*12000+64000,floor((y+4200)/12000)*12000-4200
@lru_cache(1)
def original():
    return terrain.legacyReader()
@lru_cache(12)
def heights(a,b):
    for d in [terrain.OUT,terrain.OLD/'XC',ROOT/'stage/trial']:
        p=d/(terrain.name(a,b)+'.dtm')
        if p.exists():
            assert p.stat().st_size==2*1201**2
            return np.memmap(p,'<i2',mode='r',shape=(1201,1201)),10.,.1
    if (a,b) in terrain.legacy and (a,b) not in terrain.original:
        # The Range and Lasham arm are the 31 core panels. Reuse their
        # exact 10 m vertices, including the original coast taper.
        t=np.arange(1201,dtype='i4')*10
        grid=np.empty((1201,1201),'<i2')
        for j in range(0,len(t),120):
            x,y=np.meshgrid(a+t,b+t[j:j+120])
            grid[j:j+120]=np.rint(original()(x.ravel(),y.ravel())).reshape(x.shape)
        return grid,10.,.1
    p=terrain.path(a,b)
    if p.exists():
        return np.memmap(p,'<i2',mode='r',shape=(2,2400,2400))[0],5.,.05
    return None,1.,1.
def height(x,y):
    a,b=block(x,y)
    h,d,k=heights(a,b)
    if h is not None:
        u=(x-a)/d;v=(y-b)/d
        if d==5:u-=.5;v-=.5
        i=min(h.shape[1]-2,max(0,int(u)));j=min(h.shape[0]-2,max(0,int(v)))
        r=h[j:j+2,i:i+2]
        if r.min()>-31000:
            u-=i;v-=j
            return float(k*((1-v)*((1-u)*r[0,0]+u*r[0,1])+v*((1-u)*r[1,0]+u*r[1,1])))
    return float(terrain.terrain50()[min(19999,max(0,int(y/50))),min(13999,max(0,int(x/50)))])*.1
class District:
    def __init__(self):
        self.db=connect(SRC/'towns/towns.sqlite3')
        # The earlier XC survey includes both complete models and single
        # belfries with no nave. Fit only missing fabric around the latter.
        from collections import defaultdict
        self.prior=defaultdict(list)
        for row in self.db.execute('select easting,northing,role,length_m,width_m,angle_rad from previous_architecture'):
            x,y,k,l,w,a=row
            self.prior[int(x//180),int(y//180)].append(tuple(row))
        self.obs=connect_surveys(SRC/'towns/heights.sqlite3')
        with np.load(SRC/'priority/interest.npz')as r:
            self.low=r['low'];self.high=r['high'];self.traffic=r['traffic']
    def interest(self,x,y):
        i=int((x-64000)/600);j=int((y+4200)/600)
        if 0<=j<1700 and 0<=i<1080:
            return float(self.low[j,i]),float(self.high[j,i]),int(self.traffic[j,i])
        return 0.,0.,0
    def neighbours(self,poly):
        l,b,r,t=poly.bounds
        for j in range(int((b-50)//180),int((t+50)//180)+1):
            for i in range(int((l-50)//180),int((r+50)//180)+1):
                for x,y,k,L,W,a in self.prior.get((i,j),()):
                    if x<l-L-W or x>r+L+W or y<b-L-W or y>t+L+W:continue
                    if poly.distance(sh.Point(x,y))<min(.4*min(L,W)+.96,7.):yield k
    def measure(self,t):
        r=observation(self.obs,t.uid)
        if not r or r['coverage']<.45 or r['confidence']<.32 or not r['supported_top_m']:return None
        return r
