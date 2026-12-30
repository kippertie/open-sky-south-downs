"""Check simulated starting views against local ground and a separately
supplied effective chart. This tests the game, never a flight plan."""
import os,sys,csv,json
from pathlib import Path
import numpy as np,shapely as shp
from .terrain import OLD,HOME
from .sight_review import zones

def check():
    from .current_vista import verified
    with verified(sys.argv[1]) as (file,meta):
        nav=zones(file)
        print('UK AIP effective',meta['edition'])
    idx=shp.STRtree([a[0] for a in nav])
    data=Path(sys.argv[2]) if len(sys.argv)>2 else HOME/'atlas/ridge_cameras.txt'
    ground=np.memmap(OLD/'Britain/Ground.bin',mode='r',dtype='<i2',shape=(20000,14000))
    d=np.arange(0,2501,25)
    for s in data.read_text().splitlines():
        k,*p=s.split()
        e,n,z,a,t,f,w,m,h=map(float,p)
        u,v=np.sin(np.deg2rad(a)),np.cos(np.deg2rad(a))
        x,y=e+d*u,n+d*v
        def highest(dx):
            return np.maximum(0.,ground[np.floor((y+dx*u)/50).astype(int),np.floor((x-dx*v)/50).astype(int)]*.1)
        crest=np.maximum.reduce([highest(q)for q in (0,80,-80,160,-160)])
        level=round((highest(0)[0]+z)/15.24)*15.24
        loss=level-d/31.
        alert=[]
        for j in idx.query(shp.box(x.min()-210,y.min()-210,x.max()+210,y.max()+210)):
            area,lo,hi,group,s,t1,tpe=nav[j]
            if lo>level+20:continue
            conflict=(lo+s*highest(0)<=loss+20)&(hi+t1*highest(0)>loss-20)
            if not conflict.any():continue
            hit=shp.intersects_xy(area.buffer(210.),x,y)&conflict
            if hit.any():alert.append((tpe,int(d[np.where(hit)[0][0]])))
        print(k,round(highest(0)[0]),round(level/.3048),'ft',round((loss-crest).min()),'m',alert)
if __name__=='__main__':check()
