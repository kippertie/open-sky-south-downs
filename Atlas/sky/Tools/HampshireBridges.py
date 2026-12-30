"""Create LashamSpans.bin using the same OSGB grid and surveys as Northern.py.
Run with the county survey directory, then the baked regional assets directory.
The span centrelines are OSM. The deck estimates use EA first returns where they
agree with the approach grades. No single LiDAR pixel is treated as a deck level.
"""
from pathlib import Path
import sys, struct, pickle, collections
import numpy as np
import shapely as sh
from PIL import Image
from scipy.ndimage import map_coordinates, gaussian_filter1d

root,out=map(Path,sys.argv[1:3])
W,H=28800,20400
x0,y0=460000,132000
origin=np.array([502000,108000])
first=np.empty((H//5,W//5),'f4')
for y in range(4):
    for x in range(4):
        with Image.open(root/f'lidar/first-{x0+7200*x}-{y0+5100*y}.tif') as im:
            first[1020*y:1020*(y+1),1440*x:1440*(x+1)]=np.asarray(im)[::-1]
terrain=np.fromfile(out/'LashamHeight.bin','<i2',offset=28).reshape(2041,2881)*.1
box=sh.box(x0+3.,y0+3.,x0+W-3.,y0+H-3.)
def sample(p,grid=terrain):
    step=10. if grid is terrain else 5.
    uv=(np.asarray(p)-[x0,y0])/step-(0. if grid is terrain else .5)
    return map_coordinates(grid,uv.T[::-1],order=1,mode='nearest')

width=[0,12.4,11.,9.8,8.45,7.55,7.05,6.76,4.84,3.46,3.4,2.95,2.,1.84,2.61,1.6,3.67,7.3,7.2,6.8]
def use(t):return 2 if t==16 else int(9<=t<=15)
def lines(geom):
    if geom.geom_type=='LineString':yield geom
    elif hasattr(geom,'geoms'):
        for sub in geom.geoms:yield from lines(sub)
def survey():
    ways=collections.defaultdict(list)
    for path in sorted(root.glob('*.routes')):
        routes=pickle.load(path.open('rb'))[0]
        for t,flags,poly in routes:
            if not flags&4 or poly[:,1].max()<y0 or poly[:,0].min()>x0+W:continue
            route=sh.LineString(poly)
            for ln in lines(box.intersection(route)):
                if ln.length>=.14:ways[t].append(ln)
    road=[];other=[]
    for t,v in ways.items():
        for a in lines(sh.line_merge(sh.MultiLineString(v))):
            if a.length<1.35:continue
            a=a.simplify(.055)
            (road if use(t)==0 else other).append((t,a))
    # A mapped sidewalk on the same structure should share the parapet.
    wide=[a.buffer(.5*width[t]+.55,cap_style='square') for t,a in road]
    tree=sh.STRtree(wide)
    yield from road
    for t,a in other:
        if use(t)==1 and any(wide[i].covers(a) for i in tree.query(a)):continue
        yield t,a

def build(t,line):
    mode=use(t);w=width[t]
    def points(u):return sh.get_coordinates(sh.line_interpolate_point(line,u))
    s=np.linspace(0.,line.length,int(np.ceil(line.length/3.5))+1)
    xy=points(s)
    left,right=xy[0],xy[-1]
    f0,f1=xy[1]-left,right-xy[-2]
    f0/=np.linalg.norm(f0);f1/=np.linalg.norm(f1)
    approaches=sample([left-f0*d for d in (3.,7.,12.)]+[right+f1*d for d in (3.,7.,12.)])
    # Trim the estimate from either bank. The central ground can be the
    # river bed or a depressed road, while a tree or train may top the scan.
    a,b=np.median(approaches[:3]),np.median(approaches[3:])
    limit=.046 if mode==2 else .117 if mode==1 else .081
    slope=np.clip((b-a)/(line.length+13.),-limit,limit)
    z0=(a+b)*.5+(s-line.length*.5)*slope
    g=sample(xy)
    normal=np.gradient(xy,axis=0)[:,::-1]*[-1.,1.]
    normal/=np.maximum(.01,np.linalg.norm(normal,axis=1)[:,None])
    scanned=np.array([sample(xy+normal*d,first) for d in (-.28*w,0.,.28*w)])
    below=np.quantile(scanned,.29,axis=0)
    # Favour returns tracking the chord through the cut. Require a
    # contiguous plateau before introducing additional clearance.
    relative=below-z0
    good=np.isfinite(relative)&(relative>-.9)&(relative<max(1.7,min(6.,line.length*.074)))
    observed=np.clip(np.median(relative[good]),0.,3.25) if good.sum()>=max(3,len(s)*.50) else 0.
    if mode==1:observed=min(observed,.65)
    lift=np.clip(.29+.65*observed,.26,2.2)
    z=z0+lift+(.08 if mode==2 else min(.28,line.length*.008))*np.sin(np.pi*s/line.length)
    # At grazing angles keep the road skin clear of the 10 m triangular
    # terrain. Propagate minimum heights along the span at a bounded grade.
    z=np.maximum(z,g+.24)
    if len(z)>3:z=np.maximum(z,gaussian_filter1d(z,1.38))
    for d in (1,-1):
        h=z[::d]
        for j in range(1,len(h)):h[j]=max(h[j],h[j-1]-limit*(s[1]-s[0]))
    ends=sample([left-f0*20.,right+f1*20.])
    if max(z[0]-ends[0],z[-1]-ends[1])>12. or np.min(np.linalg.norm(np.diff(xy,axis=0),axis=1))<.2:return
    # Infer access structure and material only. Individual bridge designs
    # and clearances are unknown.
    detail=0 if mode!=1 or line.length<16. else 9
    packed=np.column_stack((xy-origin,z)).astype('<f4')
    return mode,detail,w,packed,g

def main():
    data=[];hist=collections.Counter();cover=[]
    for t,line in survey():
        item=build(t,line)
        if item is None:continue
        mode,detail,w,p,g=item
        raw=struct.pack('<IBBHf',410000+len(data),detail,mode,len(p),w)+p.tobytes()
        data.append(raw);hist[mode]+=1;cover.append((line.length,float(np.max(p[:,2]-g)),mode,*p[len(p)//2,:2].astype(int).tolist()))
    assert 250<len(data)<1500
    with (out/'LashamSpans.bin').open('wb') as dst:
        dst.write(struct.pack('<8sI',b'SDDECK01',len(data)))
        dst.writelines(data)
    print('bridges',hist,'km',round(sum(row[0] for row in cover)*.001,2))
    print('clearance estimate m',np.percentile([i[1] for i in cover],[10,25,50,75,90,99,100]))
    for mode in (0,1,2):
        for row in sorted((r for r in cover if r[2]==mode and r[1]>=2.5),reverse=True)[:5]:
            print('%6.1f m  %4.1f above survey  %d  %d %d'%row)

if __name__=='__main__':main()
