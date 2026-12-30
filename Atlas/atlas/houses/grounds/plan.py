"""Survey sketch of a pilot area, showing the fitted plans and the mapped ground."""
from ..inspect import view,ROOT,sh,cv2,np
from ...monuments.land import block
from ...monuments.greens import read as civic
from ...terrain import HOME
from ...landuse import read as use
from bake.maps import read
from pathlib import Path
import argparse

def plan(x,y,w=160,scale=5,name='study'):
    x=x-w//2;y=y-w//2
    bbox=(x,y,x+w,y+w)
    bounds=sh.box(*bbox)
    canvas=np.full((w*scale,w*scale,3),[117,148,144],dtype='u1')
    def screen(p):return np.rint((np.array(p)[:,:2]-[x,y+w])*[scale,-scale]).astype('i4')
    def point(a,b):return tuple(map(int,screen([[a,b]])[0]))
    def paint(g,colour,pen=None):
        if not g.intersects(bounds):return
        for c in sh.get_parts(g):
            if isinstance(c,sh.Polygon):
                polys=[screen(r.coords) for r in [c.exterior,*c.interiors]]
                if pen is None:cv2.fillPoly(canvas,polys,colour)
                else:cv2.polylines(canvas,polys,True,colour,pen,cv2.LINE_AA)
            elif isinstance(c,sh.LineString):
                cv2.polylines(canvas,[screen(c.coords)],False,colour,pen or 1,cv2.LINE_AA)
    land=use(*bbox)
    for t,c in [('woodland',(81,113,64)),('garden',(74,133,78)),('grass',(99,156,126)),('parking',(136,141,149)),('paved',(167,181,196))]:
        for g in land.get(t,[]):paint(g,c)
    for v in civic(*bbox):
        if v['area_m2']:paint(v['geometry'],(82,120,97))
    for base in {(a,b) for e in [x,x+w]for n in [y,y+w]for a,b in [block(e,n)]}:
        db,_=read(HOME/'layers',*base)
        for k in [20,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1]:
            if k not in db:continue
            g,_,_,_=db[k]
            for obj in g[sh.intersects(g,bounds)]:
                width=1.4 if k>11 else 2.7 if k>8 else 3.4 if k==8 else 5.1
                paint(obj,(27,91,57) if k==20 else (179,199,210)if k>11 else (116,119,128),round(scale*width))
                if k<20:paint(obj,(131,144,152),1)
        folder=next((ROOT/k/'Houses' for k in ('stage','pack') if (ROOT/k/'Houses'/('%d_%d.roof'%base)).is_file()),None)
        if folder is None:continue
        for v in view(*base,folder):
            if not (x-50<v.x<x+w+50 and y-50<v.y<y+w+50):continue
            p=sh.Polygon(v.corners())
            paint(p,(69,76,91));paint(p,(49,53,70),1)
    for v in civic(*bbox):
        if v['area_m2']:continue
        cv2.circle(canvas,point(v['anchor_e'],v['anchor_n']),4,(28,35,214),-1)
    for t in range(0,w,10):
        u=t*scale
        for j in range(0,w,10):cv2.circle(canvas,(u,j*scale),1,(219,210,191),-1)
        if t%20:continue
        for s,p in [(str((x+t)%10000),(u+2,15)),(str((y+w-t)%10000),(2,u+13))]:
            for c,r in [((50,50,50),2),((253,251,248),1)]:cv2.putText(canvas,s,p,0,.36,c,r,cv2.LINE_AA)
    cv2.imwrite('../atlas-check/'+name+'.png',canvas)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('x',type=int);p.add_argument('y',type=int);p.add_argument('--name',default='study');p.add_argument('--width',type=int,default=160);p.add_argument('--scale',type=int,default=5)
    a=p.parse_args();plan(a.x,a.y,a.width,a.scale,a.name)

