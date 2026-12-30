"""Build a south-first 10 m node grid per 12 km Open Sky XC block.

Set XC_CACHE for the raw elevation and vector directories, XC_ORIGINAL to
the base application's Resources directory, and XC_PACK for the output XC
resource directory. --watch builds newly available blocks as WCS completes.

Environment Agency LiDAR Composite 1m DTM © Environment Agency copyright
and/or database right 2022. All rights reserved. Resampled to a 5 m raster
by WCS, then interpolated to 10 m nodes. Contains OS data © Crown copyright
and database right 2026. OS Terrain 50 supplies survey voids and the skyline.
Contains public sector information licensed under the Open Government
Licence v3.0. https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/
"""
import argparse
import functools
import json
import os
from pathlib import Path
import struct
import tempfile
import time

import numpy as np
from scipy import ndimage as nd

if __package__:
    from .heights import Heights, path_for
    from .skyline import CACHE, WORK, PACK, Far
else:
    from heights import Heights, path_for
    from skyline import CACHE, WORK, PACK, Far

BASE = Path(os.environ.get("XC_ORIGINAL", WORK / "original"))
# A 70 m processing border ensures the 60 m join taper and any void
# interpolation see identical source samples on either side of an edge.
P = 7
SIDE = 1201
SIZE = SIDE*SIDE*2
DD = np.arange(-P, SIDE+P)*10
terrain50 = functools.lru_cache(maxsize=1)(Far)


@functools.lru_cache(maxsize=1)
def old_grids():
    with (BASE/"Range.bin").open("rb") as f:
        if struct.unpack("<8s6i", f.read(32)) != (b"SDRANGE1",460000,92000,20,200,27,10):
            raise ValueError("Unexpected main range header")
        a = np.fromfile(f,dtype="<i2").reshape(10,27,201,201)
    if not np.array_equal(a[:,:-1,:,-1], a[:,1:,:,0]) or not np.array_equal(a[:-1,:,-1,:],a[1:,:,0,:]):
        raise ValueError("Original ground tiles disagree")
    z=np.empty((2001,5401),dtype="<i2")
    for j in range(10):
        for i in range(27):
            z[200*j:200*j+201,200*i:200*i+201] = a[j,i]
    with (BASE/"LashamHeight.bin").open("rb") as f:
        if struct.unpack("<8s5i", f.read(28)) != (b"SDNORTH1",460000,132000,10,2881,2041):
            raise ValueError("Unexpected Lasham header")
        arm=np.fromfile(f,dtype="<i2").reshape(2041,2881)
    return z,arm


def legacy(x,y):
    """Original simulator heights in decimetres at 10 m nodes within the L."""
    z,arm = old_grids()
    v=np.empty(len(x),np.float64)
    west = y>132000
    if west.any():
        v[west] = arm[(y[west]-132000)//10, (x[west]-460000)//10]
    low=~west
    if low.any():
        xx, yy = x[low], y[low]
        sx, sy = (xx-460000)//10, (np.maximum(yy,92000)-92000)//10
        i,j = sx//2,sy//2
        k,l = (sx+1)//2,(sy+1)//2
        a = (z[j,i].astype(np.float64)+z[j,k]+z[l,i]+z[l,k])*.25
        # The first Reach filmstrip begins 200 m below the legacy Range
        # heights. Continue the old boundary onto the OS shoreline smoothly.
        sea=yy<92000
        if sea.any():
            t=np.minimum(1.,(92000.-yy[sea])/145.)
            a[sea]+=t*t*(3-2*t)*(terrain50().sample(xx[sea],yy[sea])-a[sea])
        v[low]=a
    return v


def attach(a, xs, ys):
    """Tie overlapping nodes exactly and carry discrepancies over 60 m."""
    if xs[-1]<460000 or ys[0]>152400 or (ys[0]>132000 and xs[0]>488800):
        return
    old = (xs[None,:]>=460000) & (ys[:,None]>=91800) & (
        ((xs[None,:]<=568000)&(ys[:,None]<=132000)) |
        ((xs[None,:]<=488800)&(ys[:,None]<=152400)))
    if not old.any():
        return
    j,i=np.nonzero(old)
    exact=legacy(xs[i],ys[j])
    if not old.all():
        dist,nearest=nd.distance_transform_edt(~old,return_indices=True)
        outer=(dist>0)&(dist<6)
        sy,sx=nearest[:,outer]
        t=1-dist[outer]/6
        delta=legacy(xs[sx],ys[sy])-a[sy,sx]
        a[outer]+=delta*(t*t*(3-2*t))
    a[j,i]=exact


def surveyed(e,n):
    # A node is shared by four adjacent cell-centred WCS samples.
    m=10*P+5
    dtm,_,valid=Heights(CACHE/"elevation").read(e-m,n-m,12000+2*m,12000+2*m)
    if not valid.all():
        dtm[~valid]=0.
    def reduce2(a):
        return (a[::2,::2].astype(np.float64)+a[1::2,::2]+a[::2,1::2]+a[1::2,1::2])
    h=reduce2(dtm)*2.5  # average in decimetres
    count=0
    if not valid.all():
        samples=reduce2(valid)
        partial=(samples<4)&(samples>0)
        h[partial]*=4./samples[partial]
        holes=(samples==0)
        count=int(holes[P:-P,P:-P].sum())
        if holes.any():
            # Use the OS slope in larger voids. The local LiDAR residual
            # eases away over a finite kernel near the measured perimeter.
            coarse=terrain50().sample((e+DD)[None,:],(n+DD)[:,None])
            delta=np.where(holes,0.,h-coarse)
            weights=nd.gaussian_filter((~holes).astype(np.float64),1.8,radius=6)
            smooth=nd.gaussian_filter(delta,1.8,radius=6)
            h[holes]=coarse[holes]+smooth[holes]/np.maximum(weights[holes],.27)
    coast=(DD+n)<125000
    h[coast]=np.maximum(0,h[coast])
    attach(h,e+DD,n+DD)
    a=h[P:-P,P:-P]
    if not np.isfinite(a).all() or a.min()<-4000 or a.max()>=14000:
        raise ValueError(f"Out-of-range heights in {e} {n}")
    return np.rint(a).astype("<i2"), count


def ground(e,n,force=False):
    path=PACK/f"{e}_{n}.dtm"
    if path.is_file() and not force:
        if path.stat().st_size!=SIZE:
            raise ValueError(f"Short terrain tile {path}")
        return np.fromfile(path,dtype="<i2").reshape(SIDE,SIDE)
    a, voids=surveyed(e,n)
    PACK.mkdir(exist_ok=True, parents=True)
    with tempfile.NamedTemporaryFile(dir=PACK, prefix=f".{e}_{n}.", suffix=".part", delete=False) as f:
        tmp=Path(f.name)
        f.write(a.tobytes())
    if tmp.stat().st_size != SIZE:
        raise IOError(f"Short write for {path}")
    tmp.chmod(0o644)
    tmp.replace(path)
    print("Terrain",e,n,int(a.min()),int(a.max()),"dm,",voids,"OS fill nodes",flush=True)
    return a


def ready(e,n):
    return all(path_for(CACHE/"elevation",band,e+i,n+j).is_file()
               for band in ("dtm","first") for i in (0,6000) for j in (0,6000))


def verify(cells):
    wanted=set(map(tuple,cells))
    count=0
    errors=[]
    for e,n in sorted(wanted):
        a=ground(e,n)
        for de,dn in ((12000,0),(0,12000)):
            if (e+de,n+dn) not in wanted:
                continue
            b=ground(e+de,n+dn)
            d=a[:,-1]-b[:,0] if de else a[-1]-b[0]
            if np.any(d):
                errors.append((e,n,de,dn,int(np.abs(d).max()),int(np.count_nonzero(d))))
            count+=1
    print("Checked",len(cells),"terrain tiles and",count,"shared edges.",errors,flush=True)
    if errors:
        raise ValueError("Seam discrepancy")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tiles",type=Path,default=WORK/"region.json")
    parser.add_argument("--watch",type=int,default=0,help="Seconds between checks for new EA tiles")
    parser.add_argument("--force",action="store_true")
    parser.add_argument("--limit",type=int)
    args=parser.parse_args()
    finished=set()
    while True:
        cells=json.loads(args.tiles.read_text())[:args.limit]
        for e,n in cells:
            if (e,n) not in finished and ready(e,n):
                ground(e,n,args.force)
                finished.add((e,n))
        if len(finished)==len(cells) or not args.watch:
            verify(sorted(finished))
            if len(finished)!=len(cells):
                raise SystemExit(f"Pending {len(cells)-len(finished)}")
            break
        time.sleep(args.watch)
