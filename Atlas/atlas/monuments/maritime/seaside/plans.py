"""Plot height transects on the extracted pier envelopes, shore on left."""
import numpy as np,cv2,shapely as sh
from . import PUBLIC,LAND
from .level import height
from .extract import outlines,read
from .. import decks,connect,get_feature
from ...model import SRC
import argparse,math
PLOT=SRC/'study/quay'
def study(uid,site,scale=2.2):
    db=connect()
    r=get_feature(db,uid);db.close()
    name=PUBLIC[uid]
    g=r['geometry']
    a=r['axis_rad']
    # The data frame uses increasing station from the lower projection
    # to the higher one, independent of walking direction.
    m=np.array([[np.cos(a),-np.sin(a)],[np.sin(a),np.cos(a)]])
    pts=sh.get_coordinates(g)@m
    l,b=pts.min(axis=0);L,W=pts.max(axis=0)-(l,b)
    def plot(points):return (np.asarray(points)@m-(l,b))*scale+12
    obs=decks.Evidence();swath=obs.surface(g);obs.close()
    if swath is None:return
    top=height(r,swath)[0]
    x,y,z=swath
    v,u=np.indices((int(W*scale+25),int(L*scale+25)),dtype='f4')
    d=((np.stack([u,v],-1)-12)/scale+[l,b])@m.T-[x+.5,y+.5]
    h=cv2.remap(z,d.astype('f4'),None,cv2.INTER_NEAREST,borderMode=cv2.BORDER_CONSTANT,borderValue=np.nan)-top
    c=np.zeros(h.shape+(3,),dtype='u1');c[:]=[35,30,19]
    for cut,pigment in [(-99,(81,75,63)),(-.75,(146,149,143)),(.9,(125,189,185)),(2.2,(63,192,115)),(4.8,(20,160,235)),(8,(20,85,244)),(12,(144,30,246)),(18,(248,250,255))]:
        c[h>=cut]=pigment
    for i in range(0,int(L),25):
        cv2.line(c,(int(i*scale)+12,1),(int(i*scale)+12,7),(221,220,217),1)
    for item in site:
        q=item['geometry'];kind=item['kind']
        if kind=='walk':continue
        pts=plot(sh.get_coordinates(q)).astype('i4')
        if not len(pts):continue
        if len(pts)>1:cv2.polylines(c,[pts],False,(252,199,81)if kind=='building'else(250,57,245),1,cv2.LINE_AA)
        else:cv2.circle(c,pts[0],4,(252,215,51))
    PLOT.mkdir(exist_ok=True,parents=True)
    cv2.imwrite(str(PLOT/(name+'.png')),c[::-1])
    print(name,'axis',np.round(m[:,0],3),'start',np.rint([l,b]@m.T).astype(int),'L,W',round(L,1),round(W,1),'deck',round(top,2))
    for item in site:
        q=item['geometry'];kind=item['kind']
        if kind in ('walk','road','rail'):continue
        print(kind,item['uid'],np.round(np.array(q.centroid.coords[0])@m-[l,b],1),round(q.area,1),item['tags'])
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('names',nargs='*')
    args=p.parse_args()
    buildings=read()
    for uid,name in PUBLIC.items():
        if uid in LAND or uid=='w828500145'or (args.names and name not in args.names):continue
        study(uid,buildings.get(uid,[]),min(3.,1450/max(50.,outlines()[uid].length*.42)))
