"""Gather routes and hedge stations in one consistent coordinate frame.
Sources remain private to the build machine. Apps receive only clipped
segments, paint classes, inferred geometry and the necessary attribution.
"""
from .scope import *
from .. import rights
from lowlevel import streets
from lowlevel.footways import bake as walk
from lowlevel.wild import build as wild,nature
from bake.maps import read
from collections import Counter,defaultdict
import shapely as sh
import zlib,struct,time
RURAL=SRC/'rural'
PROTECT=None
def normalise(data):
    layers={}
    for k in [20,21,22,31,32,33,34,35,37,40,41,42,43,44,45,46,50,70]:
        if k not in data:continue
        g,ids,fl,w=data[k]
        if k in (21,22):
            half=np.where(w>2,np.minimum(w,160.)*.5,18 if k==22 else 8)
            g=sh.buffer(g,half+(25 if k==22 else 7),quad_segs=2)
        layers[k]=g
    return layers
class Streets:
    def __init__(self,grid):
        streets.WEST=WEST;streets.SOUTH=SOUTH;streets.COLS=cols
        streets.tiers=grid.ravel()
        stations=np.load(RURAL/'stations.npy')
        pair=((stations[:,:2]-[WEST,SOUTH])//12000).astype('i4')
        idx=pair[:,0]+pair[:,1]*54
        order=np.argsort(idx,kind='stable')
        self.index={int(key):stations[order[i:i+n]]for key,i,n in zip(*np.unique(idx[order],return_index=True,return_counts=True))}
    def build(self,x,y,db):
        k=(x-WEST)//12000+(y-SOUTH)//12000*54
        streets.items=self.index.get(k,np.empty((0,3),'f8'))
        return streets.chunk((x,y),db)
def blocked():
    # Keep historic runways and bespoke installation clear as in 280705.
    return walk.exclusions(OLD/'XC/Airfields.tsv')
class Paths:
    def __init__(self,grid,add):
        walk.BASE=np.array([WEST,SOUTH]);walk.COLUMNS=cols
        self.grid=grid;self.avoid=blocked();self.add=add
        self.legacy=walk.ExtraWays([HOME/'lowlevel/rights/ways.geojson'])
    def supplement(self,x,y):
        over=42
        features=rights.bbox((x-over,y-over,x+12000+over,y+12000+over))['features']
        pts=[];tags=[]
        for k,obj in enumerate(features):
            p=obj['properties']
            g=sh.from_geojson(json.dumps(obj['geometry']))
            for line in sh.get_parts(g):
                if line.length<1.0:continue
                k0=int(p['kind']);style=int(p.get('style')or 0)
                assert 21<=k0<=23 and 0<=style<=12
                # Seed from the geometry survives db order changes.
                key=zlib.crc32(line.wkb)
                attrs=style|128|(64 if p.get('faint')else 0)
                tags.append([k0,style,min(255,round((p.get('width')or 0)*10)),0,attrs,-int(key)-1])
                pts.append(line)
        temp=object.__new__(walk.ExtraWays)
        temp.tags=np.asarray(tags,dtype='i8').reshape(-1,6)
        temp.tree=sh.STRtree(pts)
        return temp
    def build(self,x,y,stats):
        block=x,y;grid=self.grid
        objects,clear,trail,ways,fence,boundaries=walk.buckets(RURAL/'routes',block)
        trail,ways,clear=self.legacy.append(block,trail,ways,boundaries,clear)
        if self.add:
            extra=self.supplement(x,y)
            if len(extra.tags):
                trail,ways,clear=extra.append(block,trail,ways,boundaries,clear)
                stats['supplemented']=len(extra.tags)
        ids=self.avoid.query(sh.box(x-30,y-30,x+12030,y+12030))
        if len(ids):
            exc=sh.union_all(self.avoid.geometries[ids])
            objects=objects[~sh.intersects_xy(exc,*objects[:,:2].T)]
            for g in (ways,boundaries):
                cut=sh.intersects(exc,g)
                g[cut]=sh.difference(g[cut],exc)
        objects=walk.deconflict(objects)
        gates=objects[np.isin(objects[:,2],[1,2,3])]
        objects,ids=walk.place(objects,block,grid)
        out=defaultdict(bytearray)
        for page,idx in walk.groups(ids):
            key,mat=objects[idx,2:4].T
            ranking=np.select([mat>=4,key<=4,key<=8],[3,0,1],2)
            cap=(0,13,20,32)[grid.ravel()[page]]
            at=walk.BASE+600*np.array([page%cols,page//cols])
            for j in idx[np.argsort(ranking,kind='stable')[:cap]]:
                a,b,k,m,w,h,angle,seed,bend,arm=objects[j]
                u,v=np.rint(([a,b]-at)*100).astype(int)
                out[page].extend(walk.POINT.pack(u,v,round(angle*65536/walk.TAU)%65536,round(w*100),
                                                int(k),int(m),int(h),int(seed),int(bend),int(arm)))
                stats['inferred'if m>=4 else f'point_{int(k)}']+=1
        foot=trail[:,0]!=24
        wall=fence[:,0]!=17
        bounds=walk.gap_barriers(boundaries[wall],clear)
        walk.bundle(walk.segments(bounds,fence[wall],block,grid,gates),out,grid,stats,ways[foot])
        walk.bundle(walk.segments(ways[foot],trail[foot],block,grid,log_extra=True),out,grid,stats)
        return out,clear
class Countryside:
    def __init__(self,grid,add):
        self.grid=grid
        self.roads=Streets(grid)
        self.walk=Paths(grid,add)
        self.flora=nature.cache(RURAL/'nature')
        self.keep=wild.protected(OLD,None,HOME/'sky/src/XCLandmarks.hpp')
    def build(self,x,y):
        stats=Counter()
        data,_=read(HOME/'layers',x,y)
        roads,metrics=self.roads.build(x,y,data)
        stats.update(metrics)
        paths,clear=self.walk.build(x,y,stats)
        layers=normalise(data)
        flora=wild.bitmap(layers,x,y,self.keep,self.flora)
        if len(clear):
            # Reserve a cut at the measured crossing. Keep the threshold
            # narrow so a long fence is still legible either side of it.
            for a,b,r in clear:
                i,j=round((a-x+wild.PAD-2.5)/5),round((b-y+wild.PAD-2.5)/5)
                if -5<i<flora.shape[1]+5 and -5<j<flora.shape[0]+5:
                    slice0=np.s_[max(0,j-1):max(0,j+2),max(0,i-1):max(0,i+2)]
                    ys,xs=np.ogrid[max(0,j-1):max(0,j+2),max(0,i-1):max(0,i+2)]
                    near=((xs*5+2.5+x-wild.PAD-a)**2+(ys*5+2.5+y-wild.PAD-b)**2)<(r+3.8)**2
                    flora[slice0]|=(near[:flora[slice0].shape[0],:flora[slice0].shape[1]]*wild.KEEP).astype('u1')
        ii,jj=slot(x,y);ids=np.arange(20)+ii+(jj+np.arange(20)[:,None])*cols
        lookup=np.where(self.grid[pages(x,y)],ids,-1)
        plants=wild.stations(layers.get(20,()),x,y,flora,lookup,stats)
        from ..terrain import returns
        from lowlevel.wild.evidence import lower
        band=lower(*returns(x,y))
        env=[]
        for k,page in enumerate(ids.ravel()):
            n=self.grid.ravel()[page]
            if not n:env.append((0,b'',b'',b''));continue
            u=k%20*120+2;v=k//20*120+2
            patch=flora[v:v+124,u:u+124]
            assert patch.shape==(124,124)
            low=band[v+8:v+8+124,u+8:u+8+124]
            assert low.shape==patch.shape
            stats['low_returns']+=int(np.count_nonzero(low[2:-2,2:-2]))
            raw=zlib.compress(patch.tobytes()+low.tobytes(),5)
            cover=struct.pack('<2sH',b'W2',len(raw))+raw+plants.get(page,b'')
            env.append((int(n),roads.get(page,b''),paths.get(page,b''),cover))
        return env,stats
