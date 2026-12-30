"""Find local groups without a camera path influencing their position."""
from pathlib import Path
import numpy as np, math, os, sys, struct, json
from typing import NamedTuple
from scipy.spatial import cKDTree
names='Downland Blackface WhiteHill GreyHill Heath Speckle DarkFleece Mule Angus RedPoll Charolais Hereford Highland Galloway Copper Shorthorn Friesian RedPied Jersey Ayrshire Bay Grey Chestnut BlackHorse Dun Fell Dapple Piebald Hind Stag Goat WildGoat'.split()
ranges={'sheep':(0,8),'beef':(8,16),'dairy':(16,20),'pony':(20,28),'deer':(28,30),'goat':(30,32)}
item=np.dtype([('x','u2'),('y','u2'),('bearing','u1'),('coat','u1'),('draft','u1'),('mark','u1')])
class File:
    def __init__(self,path):
        self.path=path
        magic,self.w,self.h,count,crc=struct.unpack('<8s4I',path.open('rb').read(24))
        assert magic==b'OSFARM01' and path.stat().st_size==24+4*(self.w*self.h+1)+8*count
        self.offset=np.memmap(path,'<u4','r',24,self.w*self.h+1)
        self.points=np.memmap(path,item,'r',24+self.offset.nbytes,count)
    def window(self,e,n,radius):
        i=math.floor((e-64000)/600)
        j=math.floor((n+4200)/600)
        r=int(radius/600)+2
        cells=(np.arange(max(0,i-r),min(self.w,i+r+1))[None,:]+
                     self.w*np.arange(max(0,j-r),min(self.h,j+r+1))[:,None]).ravel()
        a=self.offset[cells].astype(int);b=self.offset[cells+1].astype(int)
        c=np.repeat(cells,b-a)
        ptr=np.arange(len(c))+np.repeat(a-np.r_[0,(b-a).cumsum()[:-1]],b-a)
        animals=self.points[ptr]
        xy=np.column_stack((animals['x']*.01+64000+c%self.w*600,animals['y']*.01-4200+c//self.w*600))
        return c,ptr,animals,xy
class Aim(NamedTuple):
    east:float
    north:float
    stock:str
    yaw:float=208.
    d:float=22.
    high:float=6.
    width:float=54.
    rank:int=0
    time:float=0.
    hour:float=13.
    day:int=172
    size:int=1440
    young:bool=False
    radius:float=9750.
    field:float=-1.
    specific:int=-1
    species:int=-1
    relative:bool=False

def select(f:File,a:Aim):
    c,p,herd,xy=f.window(a.east,a.north,a.radius)
    t=herd['coat']&31
    lo,hi=ranges.get(a.stock,(0,0)) if a.stock not in names else [names.index(a.stock),names.index(a.stock)+1]
    ok=((t>=lo)&(t<hi)&((herd['coat']&32)==(32 if a.young else 0)))
    if a.species>=0:
        ok&=(np.minimum(herd['mark']>>5,5)==a.species)
        hr=(a.hour+a.time/3600.)%24
        evening=math.exp(-.19*(hr-17)**2)+.7*math.exp(-.267*(hr-6)**2)
        ok&=herd['draft']<256*(.267+.636*min(1.,evening))-2.
    if a.specific>=0:ok=p==a.specific
    q=np.nonzero(ok)[0]
    if not len(q):raise ValueError(a)
    x=xy[q]
    d=np.hypot(*(x-[a.east,a.north]).T)
    # Select a group with some space around it and at least two young if
    # available. Avoid framing a thick wall of bodies at close range.
    if a.specific>=0:j=q[0]
    else:
        within=cKDTree(xy)
        rad=np.clip(a.d*.468,9.,97.)
        close=within.query_ball_point(x,rad,return_length=True)
        count=within.query_ball_point(x,32.,return_length=True)
        goal=a.field if a.field>=0 else max(3.,min(105.,a.d*.86))
        score=(d/a.radius)*4.1+np.abs(np.log((.9+close)/goal))*1.31-.243*np.log1p(count)
        score+=(herd['draft'][q]>188)*.69
        j=q[np.argsort(score)[a.rank%len(q)]]
    result=dict(t=int(t[j]),page=int(c[j]),slot=int(p[j]),e=xy[j,0],n=xy[j,1],type=names[t[j]],
                heading=int(herd['bearing'][j]),coat=int(herd['coat'][j]),draft=int(herd['draft'][j]),mark=int(herd['mark'][j]))
    return result

def camera(name,q,a):
    x,y=q['e'],q['n']
    target=.497 if q['t']<8 else .991
    if 28<=q['t']<=29:
        kind=min(5,q['mark']>>5)
        target=(.876,.488,.666,.615,.352,.39)[kind]*(.728 if q['coat']&32 else 1.)
    yaw=(90-q["heading"]*360/256+a.yaw)%360 if a.relative else a.yaw
    t=math.radians(yaw)
    e=x-a.d*math.sin(t);n=y-a.d*math.cos(t)
    pitch=-math.degrees(math.atan2(a.high-target,a.d))
    return f'{name} {e:.3f} {n:.3f} {max(6.,a.high):.2f} {yaw:.3f} {pitch:.3f} {a.width:.3f} {a.size} {a.day} {a.hour:.5f} G {a.time:.6f} -9999 {x:.3f} {y:.3f} {a.high:.3f}'
if __name__=='__main__':
    f=File(Path(sys.argv[1]))
    project=Path(sys.argv[2])
    info={};views=[]
    for name,values in json.loads(project.with_suffix('.json').read_text()).items():
        a=Aim(**values) if isinstance(values,dict) else Aim(*values)
        q=select(f,a)
        views.append(camera(name,q,a))
        info[name]={**q,'request':a._asdict()}
    project.with_suffix('.meta').write_text(json.dumps(info,indent=2)+'\n')
    project.with_suffix('.list').write_text('\n'.join(views)+'\n')
