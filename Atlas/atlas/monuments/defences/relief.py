"""Registered surface returns and ground profiles for exposed stonework."""
from ..model import *
from ..land import height
from ...native import survey
from . import connect,bbox,site
import cv2,rasterio as rio
from contextlib import ExitStack
from functools import cached_property
class Field:
    def __init__(self,rows,extra=30):
        assert rows
        shapes=[q['geometry']for q in rows]
        left,bot,right,top=sh.total_bounds(shapes)
        self.x=floor(left)-extra;self.y=floor(bot)-extra
        self.n=int(max(right-self.x,top-self.y))+extra+1
        if self.n>3000:raise ValueError((self.n,rows[0]['site_uid']))
        wal=[]
        with ExitStack()as stack:
            def load(p):return stack.enter_context(rio.open(SRC/p))
            if bot>=163900:wal=[load(f'wales/wales_{k}.tif') for k in ('dtm','dsm')]
            self.g,h=survey(self.x,self.y,self.n,
                            load('ceh/dtm.tif'),load('ceh/dsm.tif'),wal,[])
        self.valid=np.isfinite(h)&np.isfinite(self.g)
        self.h=np.nan_to_num(h).clip(0.,60.)
        self.d=np.where(self.valid,self.h+self.g,-80.).astype('f4')
        self.med=cv2.medianBlur(self.d,3)
        self.peak=cv2.dilate(self.med,None)
        self.low=cv2.erode(self.med,None)
        self.shapes=shapes
    def read(self,a,q,default=np.nan):
        x,y=int(q[0]-self.x),int(q[1]-self.y)
        if 0<=x<self.n and 0<=y<self.n:return float(a[y,x])
        return default
    def floor(self,q):
        v=self.read(self.g,q)
        return v if np.isfinite(v)else height(*q)
    def crown(self,q,wall=True):
        h=self.read(self.peak if wall else self.med,q)
        if h< -30 and self.read(self.d,q)>-25:h=self.read(self.d,q)
        return h
    def bounds(self,p,b=1.):
        x,y,X,Y=p.bounds
        return np.s_[max(0,int(y-self.y-b)):min(self.n,int(Y-self.y+b+1)),max(0,int(x-self.x-b)):min(self.n,int(X-self.x+b+1))]
    def sample(self,p,extra=0.):
        if extra:p=p.buffer(extra,quad_segs=2)
        if p.is_empty:return [],[]
        v,u=self.bounds(p)
        xx=np.arange(u.start,u.stop)+self.x+.5
        yy=np.arange(v.start,v.stop)+self.y+.5
        mask=sh.contains_xy(p,xx[None,:],yy[:,None])&self.valid[v,u]
        return self.g[v,u][mask],self.d[v,u][mask]
    def contour(self,rows,path):
        total=self.n
        ratio=min(4.,1140/total)
        side=round(total*ratio)
        j,i=np.indices(self.g.shape)
        shade=np.clip(self.h*9.+18,0,245).astype('u1')
        shade=cv2.applyColorMap(shade,cv2.COLORMAP_INFERNO)
        shade[~self.valid]=[68,65,78]
        shade=cv2.resize(shade,(side,side),interpolation=cv2.INTER_NEAREST)
        def pts(p):return np.int32(np.round((sh.get_coordinates(p)-np.array([self.x,self.y]))*ratio))
        for q in rows:
            col=(253,227,80) if q['structural_class']=='tower' else (122,231,110) if q['structural_class']=='wall' else (236,198,165)
            for p in sh.get_parts(q['geometry']):
                for ring in sh.get_rings(p)if p.geom_type=='Polygon'else [p]:
                    cv2.polylines(shade,[pts(ring)],False,col,1,cv2.LINE_AA)
        cv2.imwrite(str(path),shade[::-1])
def elements(db,uid):
    return list(bbox(db,(140000.,56000.,506000.,445000.),site_uid=uid))
if __name__=='__main__':
    db=connect();dst=SRC/'defences/study';dst.mkdir(exist_ok=True)
    for entry in db.execute('select * from sites order by northing'):
        key=entry['uid'];rows=elements(db,key)
        terrain=Field(rows)
        g,h=terrain.sample(sh.union_all(terrain.shapes),1.)
        print(entry['name'][:15],key,terrain.n,len(g),np.round(np.percentile(h-g,[10,50,90,98]),1)if len(g)else '-')
        terrain.contour(rows,dst/(key+'.png'))
