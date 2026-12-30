"""Finite analytic edge guides for surveyed hard gliding strips only.

Keep within a modest tolerance of the mapped strip outline. Overlapping or
nonrectangular aprons and moving width transitions retain their own polygons.
Local scene coordinate convention. No runway designators or navigation fields.
"""
import math,os,struct,collections,argparse
import numpy as np
import shapely as sh
from pathlib import Path
from . import read
from ..terrain import SRC,write
def edges():
    stats=collections.Counter();out=[]
    for strip in read(0,0,700000,1200000)['strips']:
        w=strip['width_m'];kind=strip['kind'];g=strip['geometry']
        if not w or not 4<=w<=86 or kind not in ('tarmac','concrete')or g is None:continue
        line=strip['axis'].simplify(.32)
        p=line.buffer(w*.5,cap_style='flat',join_style='mitre')
        if p.intersection(g).area<.81*max(p.area,g.area):
            stats['irregular']+=1;continue
        x,y=line.centroid.coords[0]
        if math.hypot(x-467780,y-143580)<2500:continue
        stats[kind]+=1
        pts=np.array(line.coords)
        for i,(a,b) in enumerate(zip(pts,pts[1:])):
            l=np.linalg.norm(b-a)
            if l<.7:continue
            u,v=(b-a)/l
            west,south=(a+b)*.5-[502000,108000]
            # Small common extensions on internal joints avoid radial seams.
            out.append((west,south,u,v,l*.5,w*.5,1 if kind=='concrete'else 0,
                        (1 if i else 0)|(2 if i<len(pts)-2 else 0)))
    data=np.asarray(out,'<f4')
    assert data.shape[1]==8 and np.isfinite(data).all()and 0<len(data)<2500
    # Local GPU table never drops a nearby portion of a strip. Even a
    # camera within 2 km of two ends must fit within 48 parallel guides.
    d=np.linalg.norm(data[:,None,:2]-data[None,:,:2],axis=-1)
    cluster=(d<=data[:,None,4]+data[None,:,4]+4900).sum(1)
    assert cluster.max()<=48
    print('inspected',dict(stats),'segments',len(data),'overestimate of active set',int(cluster.max()))
    return struct.pack('<8sII',b'OSSTRP01',len(data),32)+data.tobytes()
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--trial',action='store_true')
    d=SRC.parent/('stage'if p.parse_args().trial else 'pack')/'Surface'
    d.mkdir(parents=True,exist_ok=True)
    write(d/'Strips.bin',edges())
