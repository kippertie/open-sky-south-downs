"""Draw perpendicular study windows around a contact in the houses layer.
Blue = original outline, white = each high footprint, orange = low. Not
shipped. No address labels, only local indices for comparison across fits.
"""
from .crosscheck import prepare
from .examine import dest,reopen
from .rowscan import ROOT,plans
import numpy as np,math,cv2,shapely as sh
from pathlib import Path

def chip(q,i,home):
    s,l=reopen('joinJ'+str(i))
    c=math.cos(q['angle']);w=math.sin(q['angle'])
    o=np.asarray([q['x'],q['y']]);O=np.array([s.x,s.y])
    r=np.array([[c,-w],[w,c]])
    a,b=252,192;ppu=9
    v,u=np.mgrid[:b,:a]
    raw=(np.stack([u-a*.5,b*.5-v],axis=-1)/ppu)@r.T+(o-O)
    j,k=np.floor(raw).astype(int).transpose(2,0,1)
    h=s.grid[k,j].clip(0,70).astype(int)
    grey=np.clip(18+3*h,20,228)
    canvas=np.stack([grey,grey,grey],axis=-1).astype('u1')
    canvas[h==0]=[67,0,70]
    def line(xy,colour):
        px=(np.array(xy)-o)@r*[ppu,-ppu]+[a*.5,b*.5]
        cv2.polylines(canvas,[np.rint(px).astype('i4')],True,colour,1,cv2.LINE_AA)
    for g,*_ in l:
        for shape in sh.get_parts(g):
            if shape.geom_type=='Polygon':line(shape.exterior.coords,(220,142,17))
    _,_,pts,a0=plans(home/(q['tile']+'.roof'))
    sel=np.nonzero(np.linalg.norm(pts-o,axis=1)<24)[0]
    for z in sel:
        row=a0[z]
        t=row['f2']*.0001;u=np.array([np.cos(t),np.sin(t)])
        E=u*row['f3']*.005;G=u[::-1]*[-1,1]*row['f4']*.005
        line(pts[z]+np.array([E+G,E-G,-E-G,-E+G]),(220,233,239))
    for j in (q['lo'],q['hi']):
        x=round(a*.5+j*ppu);h=round(.37*q['w']*ppu)
        cv2.line(canvas,(x,b//2-h),(x,b//2+h),(0,176,255),1)
    cv2.putText(canvas,str(i),(5,18),0,.55,(64,255,201),1,cv2.LINE_AA)
    return cv2.copyMakeBorder(canvas,1,1,1,1,0,value=(3,11,0))

if __name__=='__main__':
    seq,idx=prepare()
    for k in (0,15):
        z=[chip(seq[i],i,ROOT/'cache/study/nationalJ') for i in idx[k:k+15]]
        while len(z)%5:z.append(np.zeros_like(z[0]))
        cv2.imwrite(str(dest.parent/f'gables{k}.png'),np.vstack([np.hstack(z[n:n+5]) for n in range(0,len(z),5)]))

