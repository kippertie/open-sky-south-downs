"""Diagnostic longitudinal and cross profiles for the large churches."""
from pathlib import Path
import argparse,math,json
import shapely as sh
import rasterio as rio
import numpy as np
from survey import read,angle
from footprints import block
from landmarks import IDS
def inspect(label,d,a):
    uid=IDS[label];g=sh.from_wkt(d[uid][2])
    x0,y0=g.centroid.coords[0];x0=round(x0);y0=round(y0)
    theta,l,w=angle(g)
    c,s=math.cos(theta),math.sin(theta)
    E=a.elevation;fine=a.fine/(label+'-first.tif')
    if fine.exists():
        with rio.open(fine) as src,rio.open(a.fine/(label+'-dtm.tif')) as base:
            z=(src.read(1)-base.read(1))[::-1];bounds=src.bounds;step=1
    else:
        e,n=block(g.centroid,6000);first=E/f'first-{e}-{n}.tif';step=5
        if not first.exists():raise FileNotFoundError(first)
        terrain,bounds=read(E/f'dtm-{e}-{n}.tif');surface,_=read(first);z=surface-terrain
        dtm=E/'wales'/f'dtm-{e}-{n}.tif';dsm=E/'wales'/first.name
        if dtm.exists() and dsm.exists():
            welsh=read(dsm)[0]-read(dtm)[0]
            z=np.where(np.isfinite(z),z,welsh)
    m,n=z.shape
    x=np.arange(n)*step+bounds.left+.5*step-x0
    y=np.arange(m)*step+bounds.bottom+.5*step-y0
    dx=abs(x)<125.;dy=abs(y)<99.
    X,Y=np.meshgrid(x[dx],y[dy]);z=z[dy,:][:,dx]
    inside=sh.contains_xy(g,X+x0,Y+y0)&np.isfinite(z)
    if not inside.any():
        print(label,'no grid centre inside the mapped outline')
        return
    u=(c*X+s*Y)[inside];v=(c*Y-s*X)[inside];h=z[inside]
    print(f'{label} E{x0} N{y0} A{theta:.5f} step {step}m bounds',np.round([u.min(),u.max(),v.min(),v.max()]).astype(int).tolist())
    def cross(u,v):
        for i in range(-96,100,6):
            q=abs(u-i)<=3.
            if not q.any():continue
            z0=q&(abs(v)<4.)
            d=np.round([v[q].min(),v[q].max()]).astype(int)
            p95=int(np.percentile(h[q],95));p50=int(np.median(h[q]))
            middle=int(h[z0].max()) if z0.any() else 0
            print(f'{i:3d} {d[0]:3d} {d[1]:3d} {p50:2d}/{p95:2d}/{middle:2d}  '+(f'v{v[np.argmax(np.where(q,h,-1.))]:4.1f}' if p95>=30 else ''))
    cross(u,v)
    q=h>max(.74*h.max(),h.max()-14)
    print('highest region',np.round([u[q].min(),u[q].max(),v[q].min(),v[q].max(),h.max()],1).tolist())
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('candidate',type=Path);p.add_argument('elevation',type=Path);p.add_argument('fine',type=Path)
    p.add_argument('labels',nargs='*',default=list(IDS))
    a=p.parse_args();d=json.loads(a.candidate.read_text())
    for name in a.labels:inspect(name,d,a)
