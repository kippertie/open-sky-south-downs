"""Small field of view to inspect suspicious fitted gable contacts."""
from .rowscan import *
from .relief import Surface
from .inspect import view
from .test_fit import mapbox
import shapely as sh, cv2
from functools import lru_cache
@lru_cache(1)
def roofdata(folder,tile):
    return list(view(*map(int,tile.split('_')),ROOT/folder/'Houses'))
def show(e,folder):
    cx,cy=e['x'],e['y']
    width=38
    x,y=round(cx)-width//2,round(cy)-width//2
    land=Surface(*map(int,e['tile'].split('_')))
    i=x-land.x;j=y-land.y
    values=np.clip((land.grid[j:j+width,i:i+width].astype('f4')-1)*.2,0,12)[::-1]
    img=cv2.applyColorMap((values*20).astype('u1'),cv2.COLORMAP_MAGMA)
    scale=9;s=width*scale
    img=cv2.resize(img,(s,s),interpolation=cv2.INTER_NEAREST)
    if not values.any():print('No local metre survey',e['x'],e['y'])
    found=[]
    for q in roofdata(folder,e['tile']):
        if (q.x-cx)**2+(q.y-cy)**2>32**2:continue
        found.append(q)
        poly=sh.Polygon(q.corners())
        pts=mapbox([poly],x,y,width,scale)
        colour=(81,244,102) if q.use in(0,7) else (185,159,141)
        cv2.polylines(img,pts,True,colour,1,cv2.LINE_AA)
        if poly.distance(sh.Point(cx,cy))<3.8:
            z=f'{q.l:.1f}m'
            cv2.putText(img,z,(round((q.x-x)*scale)-14,round((width-q.y+y)*scale)+4),0,.37,(10,12,7),2,cv2.LINE_AA)
            cv2.putText(img,z,(round((q.x-x)*scale)-14,round((width-q.y+y)*scale)+4),0,.37,(244,247,249),1,cv2.LINE_AA)
    cv2.circle(img,(int((cx-x)*scale),int((width-cy+y)*scale)),3,(239,250,21),1,cv2.LINE_AA)
    cv2.rectangle(img,(0,0),(s,21),(42,30,17),-1)
    cv2.putText(img,f"{e['d']} {cx:.0f} {cy:.0f}   {e['span']:.2f}m",(5,14),0,.45,(225,229,182),1,cv2.LINE_AA)
    return img
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--file',default='rowsB');p.add_argument('--folder',default='stage')
    p.add_argument('--min',type=float,default=2.)
    p.add_argument('--band')
    p.add_argument('--take',type=int,default=9)
    a=p.parse_args()
    todo=[e for e in json.load(open(ROOT/'logs'/(a.file+'.json')))['examples'] if e['touching'] and (not a.band or a.band==e['d']) and e['span']>=a.min][:a.take]
    if not todo:raise SystemExit('No cases to draw')
    plots=[show(e,a.folder)for e in todo]
    cols=2 if len(plots)==4 else 3
    while len(plots)%cols:plots.append(np.zeros_like(plots[-1]))
    cv2.imwrite('../atlas-check/'+a.file+'.png',np.vstack([np.hstack(plots[i:i+cols])for i in range(0,len(plots),cols)]))

