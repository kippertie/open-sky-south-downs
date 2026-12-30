"""Choose representative cameras from mapped lines and actual arable plots.
No positions from individual flights, just map geometry and spatial weights."""
from .context import *
from ..terrain import OLD,rect
import rasterio as rio
from rasterio.windows import Window
from math import atan2,degrees
def choose(block,mode,DS):
    x,y=block
    if mode=='extra':
        temp=object.__new__(Paths).supplement(x,y)
        trail,ways=temp.tags,temp.tree.geometries
    else:
        _,_,trail,ways,_,_=walk.buckets(RURAL/'routes',block)
    good=(sh.length(ways)>155)&(sh.length(ways)<3300)&np.isin(trail[:,0],(21,22,23))
    a=ways[good];m=trail[good]
    if not len(a):return []
    at=np.linspace(.05,.95,19)[:,None]
    q=sh.get_coordinates(sh.line_interpolate_point(a,at,normalized=True)).reshape(19,len(a),2)
    # A camera should see a substantial interior stretch through a
    # cereal parcel, rather than a road or a tree canopy.
    crops=DS.read(1,window=Window(x//20,(700000-y-12000)//20,600,600))[::-1]
    i,j=np.floor((q-[x,y])/20).astype(int).T
    inside=(i>=1)&(i<599)&(j>=1)&(j<599)
    crop=crops[j.clip(0,599),i.clip(0,599)]
    cereals=(crop>=1)&(crop<=4)&inside
    length=sh.length(a)
    vigour=cereals.sum(1)
    result=[]
    for k in np.argsort(-(vigour+.002*np.minimum(length,600)+(m[:,0]==21)*.72)):
        if vigour[k]<4:continue
        nids=np.flatnonzero(cereals[k])
        i=int(nids[len(nids)//2]);pt=q[i,k]
        if not (x+55<pt[0]<x+11945 and y+55<pt[1]<y+11945):continue
        delta=q[min(i+2,18),k]-q[max(i-2,0),k]
        v=delta/np.linalg.norm(delta)
        if v[1]<-.2:v=-v
        cam=pt-63*v+np.array([v[1],-v[0]])*21
        theta=degrees(atan2(*(pt+v*48-cam)))%360
        if any(np.linalg.norm(cam-t[0])<1000 for t in result):continue
        result.append((cam,theta,int(crop[k,i]),round(length[k]),int(vigour[k])))
        if len(result)==4:break
    return result
def main():
    cases=[('LashamCut',(460000,139800),'extra',0),('PurbeckWalk',(388000,79800),'map',0),
           ('WightPath',(424000,79800),'extra',0),('ValeField',(412000,139800),'extra',0),
           ('HampshireCrop',(460000,151800),'map',0),('DownsWalk',(484000,127800),'extra',0)]
    with rio.open(SRC/'agriculture/Crops.tif')as ds:
        with open('atlas/paths.txt','w')as f:
            for key,block,flag,k in cases:
                shots=choose(block,flag,ds)
                if not shots:continue
                cam,a,c,d,n=shots[k]
                print(key,flag,c,d,n)
                print(key,*[round(v)for v in cam],31,round(a,1),-16,76,1408,190,14.1,file=f)
if __name__=='__main__':main()
