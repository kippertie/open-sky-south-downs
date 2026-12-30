"""Collect OSM power and navigation landmarks from the shared XC vector index.

The vector index stores uncut ways. A way crossing several source blocks
is used once by OpenStreetMap ID. No contact or scenery is added to the
original South Downs or Lasham arm. OSM positions and reported heights
are separated from the later rendering assumptions.
"""
from pathlib import Path
import sys
import json
import struct
import time
import os
import numpy as np
import shapely as sh

HERE=Path(__file__).resolve().parent
WORK=HERE.parent
ATLAS=os.environ.get('ATLAS_POWER')
if ATLAS:
    HERE=Path(ATLAS)
    HERE.mkdir(exist_ok=True,parents=True)
def panels():
    areas=json.loads((WORK/'region.json').read_text())
    if ATLAS: areas+=json.loads((WORK/'atlas/blocks.json').read_text())
    return areas
sys.path.insert(0,str(WORK/'bake'))
from maps import read

class OSM:
    def __init__(self, path):
        self.directory=path
    def glob(self, pattern):
        return self.directory.glob('osm_'+pattern)


def scan():
    layers=OSM(WORK/'layers')
    area=panels()
    seen=set()
    nodes=[]
    wires=[]
    files=set()
    start=time.monotonic()
    for j,(e,n) in enumerate(area):
        db, sources=read(layers,e,n)
        files.update(sources)
        for k in (23,24,60,61,62,63,64,65):
            if k not in db:continue
            geom, identities, flags, widths = db[k]
            for g,oid,h in zip(geom,identities,widths):
                i=int(oid)
                if (k,i) in seen:continue
                seen.add((k,i))
                if k<60:
                    pos=sh.get_coordinates(g)
                    if len(pos)>=2:
                        wires.append((i,k,pos))
                else:
                    nodes.append((i,k,g.x,g.y,float(h) if np.isfinite(h) else 0.))
        if j%25==0:
            print(j,len(nodes),len(wires),round(time.monotonic()-start,2),flush=True)
    nodes.sort()
    wires.sort(key=lambda p:p[:2])
    # No executable deserialisation for cached geometry.
    raw=HERE/'survey.tmp'
    with raw.open('wb') as f:
        f.write(struct.pack('<8sII',b'XCSOURCE',len(nodes),len(wires)))
        for i,k,x,y,h in nodes:f.write(struct.pack('<qBddf',i,k,x,y,h))
        for i,k,pos in wires:
            f.write(struct.pack('<qBI',i,k,len(pos)))
            f.write(np.asarray(pos,dtype='<f8').tobytes())
    raw.replace(HERE/'survey.bin')
    (HERE/'sources.json').write_text(json.dumps(dict(osm=sorted(files),region=area)))
    print('Saved',len(nodes),'point records and',len(wires),'power ways from',len(files),'extracts.',flush=True)


def read_survey():
    with (HERE/'survey.bin').open('rb') as f:
        magic,n,m=struct.unpack('<8sII',f.read(16))
        if magic!=b'XCSOURCE' or n>2500000 or m>1000000:raise ValueError("Bad source counts")
        nodes=[struct.unpack('<qBddf',f.read(29)) for _ in range(n)]
        ways=[]
        for _ in range(m):
            ident,kind,count=struct.unpack('<qBI',f.read(13))
            if not 2<=count<100000:raise ValueError("Bad source length")
            ways.append((ident,kind,np.frombuffer(f.read(16*count),'<f8').reshape(count,2)))
        if f.read(1):raise ValueError("Trailing bytes in survey")
    return nodes,ways


if __name__=='__main__':
    scan()
