"""Give a minimum level to every available tile. Priority can only add
detail. Retain the entire original club route allocation as a lower bound."""
from ..terrain import HOME,SRC,OLD,areas,legacy,write,name,stamp,full
from pathlib import Path
import numpy as np,sys,json,cv2
rows,cols=1700,1080
WEST,SOUTH=64000,-4200
def slot(x,y):return (x-WEST)//600,(y-SOUTH)//600
def pages(x,y):
    i,j=slot(x,y)
    return np.s_[j:j+20,i:i+20]
def make():
    f=SRC/'priority'
    data=np.load(f/'interest.npz')
    lo=data['low'];high=data['high']
    traffic=data['traffic'].astype('f4');belt=data['belt'];near=data['near']
    valid=np.zeros((rows,cols),bool)
    for x,y in full:valid[pages(x,y)]=True
    grid=np.zeros_like(lo,'u1')
    grid[valid]=1
    # The lesser tier retains true map geometry. The higher ones increase
    # shrub and verge density, paths through crops and ground furniture.
    local=cv2.dilate(traffic,np.ones((5,5),'u1'))
    wide=(lo>.42)|(near<=10)|(data['edge']<=7)|(local>=14)
    best=(lo>.74)|(near<=4.6)|(belt>0)|(local>=74)
    grid[valid&wide]=2
    grid[valid&best]=3
    old=np.fromfile(OLD/'XC/Detail/Priority.bin','u1').reshape(580,660)
    i,j=slot(244000,79800);oldarea=grid[j:j+580,i:i+660]
    np.maximum(oldarea,old,out=oldarea)
    # Central belt uses hand-authored local tracks, buildings and margins.
    a,b=slot(502000,108000);grid[b:b+15,a:a+40]=0
    assert grid[~valid].sum()==0
    stamp('tier populations',np.bincount(grid.ravel()).tolist(),'km2',round(np.count_nonzero(grid)*.36,1))
    stamp('legacy retained',np.count_nonzero(old),'weaker',np.count_nonzero(old>oldarea))
    assert not (old>oldarea).any()
    write(f/'environs.bin',grid.tobytes())
    return grid
if __name__=='__main__':make()
