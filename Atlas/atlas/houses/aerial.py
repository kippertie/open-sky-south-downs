"""Compare a cropped area of the packed buildings and the height observations.
Local diagnostic only. Blue outlines show reported OSM buildings, amber
lines show OS buildings and white lines show the chosen building plan.
No residential point positions, personal identifiers or tags are drawn.
"""
import sys,os
import cv2,numpy as np,shapely as sh
from .inspect import view,ROOT
from .outline import survey
from .read_roofs import read
from .relief import Surface
def compare(x,y,w,h,dest,base=None,res=3):
    a=x-(x-4000)%12000;b=y-(y-7800)%12000
    s=Surface(a,b)
    region=sh.box(x-w/2,y-h/2,x+w/2,y+h/2)
    gc=np.mgrid[y+h//2-1:y-h//2-1:-1,x-w//2:x+w//2]
    d=s.above(gc[1],gc[0])[0].astype(np.float32)
    dy,dx=np.gradient(d)
    v=np.clip(47+d*1.48+1.6*dy-.8*dx,0,255).astype('uint8')
    img=cv2.cvtColor(cv2.resize(v,(res*w,res*h)),cv2.COLOR_GRAY2BGR)
    def plot(out,g,col):
        for r in sh.get_parts(g):
            pts=(np.array(r.exterior.coords)-[x-w/2,y+h/2])*[res,-res]
            cv2.polylines(out,[np.rint(pts).astype(np.int32)],True,col,1,cv2.LINE_AA)
    before=img.copy()
    for f,c in ((survey(a,b),(18,143,245)),(read(a,b)[0],(248,180,73))):
        for g in f[sh.intersects(f,region)]:plot(before,g,c)
    after=img.copy()
    for m in view(a,b,base or ROOT/'stage/Houses'):
        if abs(m.x-x)>w/2+m.l+m.w or abs(m.y-y)>h/2+m.l+m.w:continue
        plot(after,sh.Polygon(m.corners()),(240,254,245)if m.use else (159,230,113))
    cv2.imwrite(dest,np.hstack([before,img,after]))
if __name__=='__main__':compare(*map(int,sys.argv[1:5]),sys.argv[5])
