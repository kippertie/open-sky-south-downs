"""Check every maintenance position against rendered ground, hangars and neighbours."""
from pathlib import Path
import math, re, sys
import numpy as np
from scipy.ndimage import map_coordinates
from shapely.affinity import rotate,translate
from shapely import Polygon,box,unary_union,Point

path=Path(sys.argv[1])
z,road=np.fromfile(path/'air'/'stands.bin','<f4').reshape(2,421,421)
rows=Path('sky/src/ClubSites.hpp').read_text().split('Stand apron[]={')[1].split('};')[0]
stands=[tuple(map(float,a.split(','))) for a in re.findall(r'\{([^}]+)\}',rows)]
assert len(stands)==12 and z.min()>160 and z.max()<190
W,S=-34945,35015
def place(shape,x,y,h):return translate(rotate(shape,-h,origin=(0,0),use_radians=True),x,y)
houses=[]
for r in (path/'Resources/ClubHouses.tsv').read_text().splitlines():
    x,y,l,b,h,*_=map(float,r.split())
    if W-60<=x<W+481 and S-60<=y<S+481:
        houses.append(place(box(-l/2,-b/2,l/2,b/2),x,y,-math.radians(h)))
walls=unary_union(houses)
rhs=[(.0,18.84),(.96,18.5),(1.86,16.),(2.04,13.),(2.04,5.5),(4.47,4.52),(4.47,6.15),
     (7.06,6.15),(7.06,3.),(17.92,-3.54),(17.92,-5.81),(2.03,-3.63),(2.03,-11.35),
     (6.29,-15.6),(6.29,-17.58),(1.,-17.05),(.23,-18.81)]
profile=Polygon(rhs+[(-x,y) for x,y in reversed(rhs[1:])])
def world(x,y,h,q):
    u,v=q[:,0],q[:,1]
    return x+u*np.cos(h)+v*np.sin(h),y+v*np.cos(h)-u*np.sin(h)
def peak(x,y,h,q):
    a,b=world(x,y,h,q)
    return map_coordinates(z,[b-S,a-W],order=1,cval=-1000.)
contacts=np.array([[-3.795,.995],[3.795,.995],[0.,13.715]])
wheels=np.array([[s*3.795+i,.995] for s in (-1.,1.) for i in (-.51,.51)]+[[.33,13.715],[-.33,13.715]])
under=[]
for v in np.arange(-16.,17.5,1.2):
    for u in (-1.35,0.,1.35):
        under.append((u,v,1.46 if v>=-10 else 2.12))
for s in (-1.,1.):
    for v in np.arange(2.01,6.4,.54):
        for u in (4.8,5.75,6.7):under.append((s*u,v,.655))
    for u in np.arange(2.,17.9,.7):
        for v in np.arange(-3.6-.102*u,5.4-.512*u,1.01):under.append((s*u,v,1.98+.088*u))
under=np.array(under)
pts=np.concatenate((contacts,wheels,under[:,:2]))
def details(x,y,h,key):
    zz=peak(x,y,h,pts)
    l,r,n=zz[:3]
    a=(r-l)/7.59
    b=(n-.5*(l+r))/12.72
    root=(l+r)*.5-.995*b
    residual=(root+a*pts[:,0]+b*pts[:,1])-zz
    return (float(np.degrees(np.arctan(np.hypot(a,b)))),float(max(abs(residual[3:9]))),float(np.min(under[:,2]+residual[9:])))
def verify(stands):
    footprints=[place(profile,*r[:3]) for r in stands]
    allok=True
    print('n   x      y   slope(deg) axle(mm) belly(m) hangar(m) neighbour(m)')
    for k,r in enumerate(stands):
        q=footprints[k]
        d,w,b=details(*r);bc=walls.distance(q)
        nc=min(t.distance(q) for t in footprints if t!=q)
        ok=d<=2.0 and w<=.036 and b>=.32 and bc>=1.8 and nc>=2.7
        print('%2d %6d %5d    %5.2f   %4.1f     %5.2f     %5.2f     %5.2f'%(k,r[0],r[1],d,w*1000,b,bc,nc),'OK' if ok else 'check')
        allok&=ok
    return allok
def diagram(stands,target):
    import cv2
    dy,dx=np.gradient(z)
    e=np.clip(211.+4.*(z-176.)+dx*37+dy*72,25,240)
    roughness=np.clip(np.hypot(dx,dy)*1.99,0.,1.)
    image=np.stack([e-135*roughness,e-106*roughness,e+30*roughness],axis=-1)
    image[road>64]=[207,181,155]
    src=cv2.resize(np.clip(image[::-1],0,255).astype('uint8'),(842,842))
    def p(q):return np.array([(round(2*(x-W)),round(2*(S+420-y))) for x,y in q.exterior.coords],np.int32)
    for h in houses:cv2.fillPoly(src,[p(h)],(74,74,79))
    for i,r in enumerate(stands):
        x,y,h,_=r
        q=place(profile,x,y,h)
        cv2.fillPoly(src,[p(q)],(93,126,31))
        cv2.putText(src,str(i),(round(2*(x-W))-6,round(2*(S+420-y))+5),cv2.FONT_HERSHEY_SIMPLEX,.53,(255,243,191),2)
    cv2.imwrite(str(target),src)
if __name__=='__main__':
    diagram(stands,path/'air'/'survey.png')
    sys.exit(0 if verify(stands) else 2)

