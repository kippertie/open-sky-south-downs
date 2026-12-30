"""Retain narrow bands of low first returns omitted by the tree survey."""
import argparse
import csv
import json
import struct
import sys
import zlib
from collections import defaultdict
from pathlib import Path
import numpy as np
import cv2

cv2.setNumThreads(1)
PITCH, CELL, PAD = 124, 5, 60


def lower(dtm, first, valid):
    # The main survey accepts canopy from 1.48 m upwards. Look below
    # that threshold only where scattered taller returns support a line.
    h = np.where(valid & np.isfinite(first), first-dtm, 0.)
    mass = (h >= .8).astype(np.uint8)
    upper = ((h >= 1.48) & (h <= 12.5)).astype(np.uint8)
    def nearby(v):
        return cv2.boxFilter(v, -1, (5, 5), normalize=False)
    sparse = nearby(mass) <= 15
    support = nearby(upper) >= 2
    accepted = sparse & support & (h >= .8) & (h < 1.48)
    return np.where(accepted, np.rint((h - .8)*10).astype('i4').clip(0, 6)+1, 0).astype('u1')


def run(args):
    sys.path.insert(0, str(args.toolkit))
    sys.path.insert(0, str(args.payload))
    from elevation.heights import Heights
    import payload
    raw = Heights(args.elevation)
    supplement = Heights(args.supplement) if args.supplement else None
    staged = {}
    chunks = defaultdict(list)
    with args.priority.open() as f:
        for row in csv.DictReader(f):
            page, e, n = (int(row[k]) for k in ('id','e','n'))
            x, y = e - (e - 460000)%6000, n - (n - 91800)%6000
            if args.block and [e-(e-460000)%12000, n-(n-91800)%12000] != args.block:
                continue
            chunks[x,y].append((page,e-x,n-y))
    with args.original.open('rb') as f:
        sig, length, n = struct.unpack('<8sII',f.read(16))
        assert sig == b'OSXCLD01' and length == 660*580
        source = {page:f.read(k) for page,k in struct.iter_unpack('<II',f.read(8*n))}
        assert not f.read(1) and len(source)==n
    panels = {(x+u,y+v) for x,y in json.loads(args.region.read_bytes())
              for u in (0,6000) for v in (0,6000)}
    # Original five Lasham panels and 22 more within 35 km of Lasham.
    # These have an older base survey outside the wider WCS footprint.
    with args.panels.open() as f:
        panels.update((int(r['e']),int(r['n'])) for r in csv.DictReader(f))
    hits = legacy = 0
    # Read each 6 km source tile once, in ascending BNG order.
    for j, ((x,y), jobs) in enumerate(sorted(chunks.items())):
        if (x,y) in panels:
            use = supplement if supplement and (args.supplement / f"dtm-{x}-{y}.tif").is_file() else raw
            grid = lower(*use.read(x-PAD,y-PAD,6000+2*PAD,6000+2*PAD))
            # The legacy survey lacks the original low returns. Mask
            # neighbouring legacy cells consistently in the page gutters.
            for i in (-1,0,1):
                for j0 in (-1,0,1):
                    if (x+i*6000,y+j0*6000) in panels:
                        continue
                    a,b = PAD//CELL,1200+PAD//CELL
                    # Both sides of a seam share two neighbouring
                    # cells. Reserve the same edge also at corners.
                    spans=[slice(None,a+2),slice(a-2,b+2),slice(b-2,None)]
                    grid[spans[j0+1],spans[i+1]]=0
        else:
            legacy+=len(jobs)
            grid=np.zeros((1200+2*PAD//CELL,)*2,'u1')
        for page,dx,dy in jobs:
            u, v = (dx + PAD)//CELL-2, (dy + PAD)//CELL-2
            band = grid[v:v+PITCH, u:u+PITCH]
            assert band.shape==(PITCH,PITCH)
            hits += int(np.count_nonzero(band[2:-2,2:-2]))
            record = source[page]
            marker, k = struct.unpack_from('<2sH',record)
            assert marker==b'W1'
            original = zlib.decompress(record[4:4+k])
            assert len(original)==PITCH*PITCH
            packed = zlib.compress(original + band.tobytes(),5)
            staged[page] = struct.pack('<2sH',b'W2',len(packed))+packed+record[4+k:]
        if not j%50:
            print(j, '/', len(chunks), 'panels', len(staged), 'pages', hits, 'low cells', flush=True)
    assert staged
    if not args.block:
        assert len(staged)==len(source)
    payload.write(args.output, staged)
    print(len(staged), 'pages', hits, 'low cells',legacy,'legacy pages')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ('priority','original','elevation','output'):
        p.add_argument(arg,type=Path)
    p.add_argument('--toolkit',type=Path,default=Path(__file__).resolve().parents[2])
    p.add_argument('--payload',type=Path,default=Path(__file__).resolve().parents[1])
    p.add_argument('--region',type=Path,required=True,help='JSON list of 12 km XC blocks with archived elevations')
    p.add_argument('--panels',type=Path,default=Path(__file__).with_name('priority-panels.csv'))
    p.add_argument('--supplement',type=Path,help='optional separate directory containing the additional 6 km panels')
    p.add_argument('--block',type=int,nargs=2)
    run(p.parse_args())
