"""Local diagnostic of footprint registration against the raw elevation survey."""
from .read_roofs import read,cache
from ..monuments.inspect_survey import rl
from bake.maps import read as vector
from pathlib import Path
import cv2,numpy as np,shapely as sh
def mapbox(geom,x,y,h,scale):
  return [np.rint((sh.get_coordinates(g)-[x,y+h])*[scale,-scale]).astype('i4') for p in geom for g in sh.get_parts(p)]
def show(x=395895,y=81780,w=380,h=350,homes=None,stem='village'):
    a=64000+(x-64000)//12000*12000;b=-4200+(y+4200)//12000*12000
    g,t=rl(x,y,w,h)
    area=sh.box(x,y,x+w,y+h)
    os=vector(Path('layers'),a,b)[0][71][0];os=os[sh.intersects(os,area)]
    osm,meta=read(a,b);ok=sh.intersects(osm,area);osm= osm[ok];meta=meta[ok]
    print('OS',len(os),'OSM',len(osm),'OSM types',np.bincount(meta[:,0]))
    scale=3
    s=np.clip(np.nan_to_num(t-g),0,14)
    pix=cv2.resize(cv2.cvtColor(np.minimum(200,12+np.flipud(s)*17).astype('u1'),cv2.COLOR_GRAY2BGR),(w*scale,h*scale),interpolation=cv2.INTER_NEAREST)
    if homes is None:
        cv2.polylines(pix,mapbox(os,x,y,h,scale),True,(253,111,0),2)
        cv2.polylines(pix,mapbox(osm,x,y,h,scale),True,(20,247,243),1,cv2.LINE_AA)
    else:cv2.polylines(pix,mapbox(homes,x,y,h,scale),True,(115,235,57),1,cv2.LINE_AA)
    f=cache/'points'/f'{a}_{b}.npy'
    if f.exists():
        pts=np.load(f)
        pts=((pts-[x,y+h])*[scale,-scale]).round().astype(int)
        ok=((pts[:,0]>=0)&(pts[:,1]>=0)&(pts[:,0]<w*scale)&(pts[:,1]<h*scale))
        for u,v in pts[ok]:cv2.circle(pix,(u,v),3,(110,64,243),-1,cv2.LINE_AA)
    cv2.imwrite('../atlas-check/'+stem+'.jpg',pix)
if __name__=='__main__':show()
