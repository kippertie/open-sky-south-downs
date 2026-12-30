"""Compare mapped stonework with 1 m ground and surface returns."""
import os,sys
from pathlib import Path
import numpy as np, shapely as sh, cv2
import rasterio as rio
from rasterio.windows import from_bounds
from ..towns.catalogue import connect, get, descendants
src=Path(os.environ['XC_CACHE'])
def rl(x,y,w,h):
    def read(kind):
        with rio.open(src/'ceh'/(kind+'.tif')) as r:
            a=r.read(1,window=from_bounds(x,y,x+w,y+h,r.transform)).astype('f4')*.001
            a[a< -200]=np.nan
            return a[::-1]
    return read('dtm'),read('dsm')
if __name__=='__main__':
    x,y,w,h=395780,82130,285,230
    g,d=rl(x,y,w,h);k=d-g
    db=connect(src/'towns/towns.sqlite3')
    def sample(q,a):
        u,v=sh.get_coordinates(q).T
        return a[(v-y).astype(int),(u-x).astype(int)]
    heat=cv2.applyColorMap(np.minimum(255,30+np.clip(k,0,24)*9).astype('u1'),cv2.COLORMAP_INFERNO)
    heat=cv2.resize(heat[::-1],(w*4,h*4),interpolation=cv2.INTER_NEAREST)
    for t in descendants(db,'w143114928'):
        for part in sh.get_parts(t.geometry):
            p=sh.get_coordinates(part)
            if t.uid in ['w148368366','w148368458','w148368377','w148368357','w148368450']:
                print(t.uid, np.round(p-[395000,82000],1).tolist()[:32])
            z=sample(part,g);a=sample(sh.segmentize(part,.5),cv2.dilate(d,None))
            cv2.polylines(heat,[np.rint((p-[x,y+h])*[4,-4]).astype('i4')],False,(170,255,110),1,cv2.LINE_AA)
            cv2.putText(heat,t.uid[-3:],(int(4*(p[0,0]-x)),int(4*(y+h-p[0,1]))),cv2.FONT_HERSHEY_SIMPLEX,.4,(235,255,255),1,cv2.LINE_AA)
    cv2.imwrite('../atlas-check/corfe.jpg',heat)
