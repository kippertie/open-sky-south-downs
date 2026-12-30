"""Top-down height check in a building's own axes. No imagery or labels
from external sources. The underlying grid is a DSM minus DTM survey."""
from .inspect import view,ROOT
from .relief import Surface
from .read_roofs import read
from ..terrain import name,write
from math import sin,cos,floor
import sys,cv2,numpy as np,shapely as sh

def arrays(x,y,p,r):
    c,s=cos(r),sin(r)
    return np.stack(((x-p[0])*c+(y-p[1])*s,(y-p[1])*c-(x-p[0])*s),-1)

def run(label,x,y,r,a,b,pack='stage'):
    X=(x-64000)//12000*12000+64000;Y=(y+4200)//12000*12000-4200
    X=int(X);Y=int(Y)
    dest=ROOT/'cache/study/blocks';dest.mkdir(parents=True,exist_ok=True)
    file=dest/(label+'.npz')
    info=[x,y,r,a,b]
    if file.exists()and np.array_equal(np.load(file)['query'],info):
        h=np.load(file)['grid']
    else:
        f=Surface(X,Y,True)
        u=np.arange(-a,a,.25);v=np.arange(b,-b,-.25)[:,None]
        h,good=f.above(x+u*cos(r)-v*sin(r),y+u*sin(r)+v*cos(r))
        assert good
        np.savez_compressed(file,grid=h,query=info)
    d=cv2.applyColorMap((h.clip(0,68)*3.7).astype('u1'),cv2.COLORMAP_VIRIDIS)
    def show(P):
        return np.rint((P+[a,-b])*[4,-4]).astype(int)
    for i in range(-int(a),int(a)+1,10):
        for j in range(-int(b),int(b)+1,10):
            u,v=show(np.array([i,j]))
            cv2.drawMarker(d,(u,v),(123,126,168),cv2.MARKER_CROSS,7,1)
            if j==0:cv2.putText(d,str(i),(u+3,v+6),0,.31,(245,245,239),1,cv2.LINE_AA)
            if i==0:cv2.putText(d,str(j),(u+4,v-3),0,.31,(240,244,243),1,cv2.LINE_AA)
    circle=sh.Point(x,y)
    g,_=read(X,Y)
    q=g[sh.dwithin(g,circle,max(a,b))]
    for geom in q:
        pts=arrays(*sh.get_coordinates(geom).T,(x,y),r)
        cv2.polylines(d,[show(pts)],True,(224,221,216),1,cv2.LINE_AA)
    notes=[]
    for t in view(X,Y,ROOT/pack/'Houses'):
        if (t.x-x)**2+(t.y-y)**2>max(a,b)**2:continue
        u,v=arrays(t.x,t.y,(x,y),r)
        if not (-a<u<a and -b<v<b):continue
        notes.append([t.x,t.y,u,v,t.l,t.w,t.h*.1,t.rise*.1,t.use,t.meta[0],t.angle,t.meta[4]>>6])
        pts=arrays(*np.array(t.corners()).T,(x,y),r)
        cv2.polylines(d,[show(pts)],True,(42,146,255),1,cv2.LINE_AA)
        cv2.putText(d,str(len(notes)),tuple(show(np.array([u,v]))),0,.38,(31,65,251),1,cv2.LINE_AA)
    np.savetxt(dest/(label+'.txt'),np.array(notes),fmt='%.3f')
    cv2.imwrite(str(dest/(label+'.png')),d)
if __name__=='__main__':run(sys.argv[1],*map(float,sys.argv[2:]))
