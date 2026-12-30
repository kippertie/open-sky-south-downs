"""Assemble the 50 m OS Terrain ground outside the EA area and inside voids.

Contains OS data © Crown copyright and database right 2026. OS Terrain 50,
ASCII Grid and GML (Grid), May 2026. The input strings are metres above
Ordnance Datum Newlyn. Averages of neighbouring cell centres form the shared
nodes. Heights over offshore tiles absent from this product are sea level.
"""
import io
import json
import os
import struct
import zipfile
from pathlib import Path

import numpy as np

WORK = Path(__file__).resolve().parent.parent
CACHE = Path(os.environ.get("XC_CACHE", Path(__file__).resolve().parent.parent / "cache"))
PACK = Path(os.environ.get("XC_PACK", WORK / "pack" / "XC"))
FAR = PACK / "Far.dtm"
ARCHIVE = CACHE / "vector" / "terr50_gagg_gb.zip"
HEADER = struct.Struct("<8s5i")
MAGIC = b"OSXCFAR1"
ZOOM = 50
SKIRT = 18000


def extents(path=WORK/"extent.json"):
    cells = json.loads(path.read_text())
    xs, ys = zip(*cells)
    return min(xs)-SKIRT, min(ys)-SKIRT, max(xs)+12000+SKIRT, max(ys)+12000+SKIRT


def build(path=FAR, archive=ARCHIVE):
    west, south, east, north = extents()
    cols = (east-west)//ZOOM + 1
    rows = (north-south)//ZOOM + 1
    z = np.zeros((rows+1,cols+1), np.float32)
    keys = set()
    with zipfile.ZipFile(archive) as zf:
        for k in zf.namelist():
            if not k.lower().startswith("data/") or not k.lower().endswith(".zip"):
                continue
            with zipfile.ZipFile(io.BytesIO(zf.read(k))) as grid:
                key=next(k for k in grid.namelist() if k.lower().endswith(".asc"))
                with grid.open(key) as f:
                    h = dict(f.readline().decode("ascii").lower().split() for _ in range(5))
                    if h["ncols"] != "200" or h["nrows"]!="200" or float(h["cellsize"]) != ZOOM:
                        raise ValueError(f"Unexpected OS Terrain grid {k}")
                    x,y = (int(float(h[corner])) for corner in ("xllcorner", "yllcorner"))
                    if not west-10000 <= x <= east or not south-10000 <= y <= north:
                        continue
                    if (x,y) in keys or x%10000 or y%10000:
                        raise ValueError(f"Unexpected OS Terrain origin {k}")
                    a=np.fromstring(f.read().decode("ascii"), dtype=np.float32, sep=" ").reshape(200,200)[::-1]
                    if not np.isfinite(a).all() or a.min() < -400 or a.max() > 1400:
                        raise ValueError(f"Invalid OS Terrain values in {k}")
                    i,j=(x-west)//ZOOM+1,(y-south)//ZOOM+1
                    x0,x1=max(0,i),min(cols+1,i+200)
                    y0,y1=max(0,j),min(rows+1,j+200)
                    if x0<x1 and y0<y1:
                        z[y0:y1,x0:x1] = a[y0-j:y1-j,x0-i:x1-i]
                        keys.add((x,y))
    # Interior squares here lie on dry land. Reject an incomplete input
    # instead of silently synthesising water inland.
    area = json.loads((WORK/"extent.json").read_text())
    holes = [(x,y) for x in range(west//10000*10000,east+1,10000)
             for y in range(max(160000,south//10000*10000),north+1,10000)
             if 320000<=x<=560000 and (x,y) not in keys
             and any(ex-SKIRT-10000 < x < ex+12000+SKIRT and ny-SKIRT-10000 < y < ny+12000+SKIRT
                     for ex,ny in area)]
    if holes:
        raise ValueError(f"Missing inland OS squares {holes}")
    path.parent.mkdir(exist_ok=True,parents=True)
    tmp = path.with_suffix(f".{os.getpid()}.part")
    with tmp.open("wb") as out:
        out.write(HEADER.pack(MAGIC,west,south,ZOOM,cols,rows))
        for offset in range(0,rows,200):
            b=z[offset:offset+201]
            notes=(b[:-1,:-1]+b[1:,:-1]+b[:-1,1:]+b[1:,1:]) * 2.5
            # Inland quarries can extend well below datum. Only the
            # southern coastal strip has its sea level clamped.
            coastal = np.arange(offset,offset+len(notes))*ZOOM+south < 125000
            notes[coastal] = np.maximum(0.,notes[coastal])
            out.write(np.rint(notes).astype("<i2").tobytes())
    if tmp.stat().st_size != HEADER.size+rows*cols*2:
        raise ValueError("Short terrain write")
    tmp.replace(path)
    print("OS Terrain 50:",len(keys),"10 km squares;",cols,rows,"nodes;",
          west,south,east,north,"BNG; peak",float(z.max()),"m",flush=True)


class Far:
    def __init__(self, path=FAR):
        with path.open("rb") as f:
            magic, self.x, self.y, step, w, h = HEADER.unpack(f.read(HEADER.size))
        if magic != MAGIC or step != ZOOM or path.stat().st_size != HEADER.size + 2*w*h:
            raise ValueError(f"Incompatible terrain file {path}")
        self.z = np.memmap(path, dtype="<i2", mode="r", offset=HEADER.size, shape=(h,w))

    def sample(self,x,y):
        """Return bilinear heights in decimetres for matching coordinate arrays."""
        x = np.asarray(x)-self.x
        y = np.asarray(y)-self.y
        i,j = x//ZOOM,y//ZOOM
        if i.min()<0 or j.min()<0 or i.max()+1>=self.z.shape[1] or j.max()+1>=self.z.shape[0]:
            raise IndexError("Outside Terrain 50 mosaic")
        u,v = x%ZOOM, y%ZOOM
        # Integer arithmetic at 10 m bake nodes keeps matching edge values.
        return (((ZOOM-u)*self.z[j,i] + u*self.z[j,i+1])*(ZOOM-v) +
                ((ZOOM-u)*self.z[j+1,i] + u*self.z[j+1,i+1])*v)/(ZOOM*ZOOM)


if __name__=="__main__":
    build()
