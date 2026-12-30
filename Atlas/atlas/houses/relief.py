"""Window access to roof profiles at the best available survey resolution."""
from pathlib import Path
import os,numpy as np,cv2,rasterio as rio
from ..native import survey
from ..terrain import SRC,path,intersects,rect,scottish
from functools import lru_cache
@lru_cache(1)
def scots():return [p for p in scottish() if p['dtm']['metre']<=1 and 'dsm' in p]
def encoded(v):
    return np.where(np.isfinite(v),1+np.clip(np.rint(v*5),0,254),0).astype('u1')
class Surface:
    def __init__(self,x,y,detailed=True):
        self.x=x-200;self.y=y-200
        self.side=12400
        self.grid=None;self.levels=None
        if detailed:
            self.fine(x,y)
        self.sparse=np.zeros((2480,2480),'u1')
        for u in (x-12000,x,x+12000):
            for v in (y-12000,y,y+12000):
                if not path(u,v).exists():continue
                f=np.memmap(path(u,v),'<i2',mode='r',shape=(2,2400,2400))
                i,j=(u-self.x)//5,(v-self.y)//5
                l,b=max(0,i),max(0,j);r,t=min(i+2400,2480),min(j+2400,2480)
                q=f[1,b-j:t-j,l-i:r-i]
                self.sparse[b:t,l:r]=np.where(q!=-32768,1+np.clip(np.rint(q*.25),0,254),0).astype('u1')
    def fine(self,x,y):
        edge=self.side;extent=(self.x,self.y,self.x+edge,self.y+edge)
        group=[p for p in scots()if intersects(extent,p['dtm']['bounds'])] if y>510000 else []
        wal=[]
        if (SRC/'wales/wales_dsm.tif').exists()and intersects(extent,(164990,163990,356005,397010)):
            wal=[rio.open(SRC/'wales'/('wales_'+k+'.tif'))for k in ('dtm','dsm')]
        with rio.open(SRC/'ceh/dtm.tif')as d,rio.open(SRC/'ceh/dsm.tif')as s:
            for a in range(0,edge,2480):
                for b in range(0,edge,2480):
                    xx=self.x+a;yy=self.y+b
                    g,h=survey(xx,yy,2480,d,s,wal,group)
                    if not np.isfinite(h).any():continue
                    if self.grid is None:
                        self.grid=np.zeros((edge,edge),'u1')
                        self.levels=np.full((edge//2,edge//2),-32768,'<i2')
                    # Two-metre means places adjacent crowns on a common
                    # datum without retaining the full 1 m terrain twice.
                    avg=cv2.resize(g,(1240,1240),interpolation=cv2.INTER_AREA)
                    self.levels[b//2:b//2+1240,a//2:a//2+1240]=np.where(np.isfinite(avg),np.rint(avg*20.),-32768).astype('<i2')
                    self.grid[b:b+2480,a:a+2480]=encoded(h)
        for p in wal:p.close()
    def ground(self,x,y):
        if self.levels is None:return np.full(len(x),np.nan)
        a=((x-self.x)*.5-.5).clip(0,self.side//2-1.001);b=((y-self.y)*.5-.5).clip(0,self.side//2-1.001)
        u=a.astype(int);v=b.astype(int);f=a-u;h=b-v
        def z(i,j):
            t=self.levels[v+j,u+i];return np.where(t==-32768,np.nan,.05*t)
        return (1-h)*((1-f)*z(0,0)+f*z(1,0))+h*((1-f)*z(0,1)+f*z(1,1))
    def above(self,x,y):
        a=(x-self.x).astype('i4').clip(0,self.side-1);b=(y-self.y).astype('i4').clip(0,self.side-1)
        if self.grid is not None:
            q=self.grid[b,a]
            if np.count_nonzero(q)>.65*q.size:return q,True
        return self.sparse[b//5,a//5],False
    def metre(self,x,y):
        if self.grid is None:return False
        i=int(x-self.x);j=int(y-self.y)
        return 0<=i<self.side and 0<=j<self.side and self.grid[j,i]>0
