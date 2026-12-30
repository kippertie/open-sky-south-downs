"""Independent check for WCS all-zero replies outside the surveyed coast.

The reader converts only wholly zero files into missing data. Require
the entire corresponding OS Terrain 50 footprint to be at or below
datum. A positive independent height requires manual review.
"""
import argparse
from pathlib import Path
import json
from collect import blocks
from heights import BANDS,E0,N0,STEP,PAD,blank_panel,path_for
from ground import ground,ready
from skyline import WORK,CACHE,Far


def check(args):
    far=Far()
    rebuild=set()
    empty=0
    for x,y in sorted(set(blocks(args))):
        for k in BANDS:
            p=path_for(CACHE/'elevation',k,x,y).with_suffix('.json')
            if not p.exists():continue
            meta=json.loads(p.read_text())
            if not blank_panel(meta):continue
            i=(x-PAD-far.x)//50
            j=(y-PAD-far.y)//50
            u=(x+STEP+PAD-far.x)//50+2
            v=(y+STEP+PAD-far.y)//50+2
            if i<0 or j<0 or u>far.z.shape[1] or v>far.z.shape[0]:
                raise ValueError(f'Outside independent terrain {p.name}')
            z=far.z[j:v,i:u]
            if z.max()>0:raise ValueError(f'All-zero source overlaps possible land {p.name}')
            print('Wholly zero panel, OS Terrain 50 range (dm)',z.min(),z.max(),k,x,y,flush=True)
            empty+=1
            rebuild.add((E0+(x-E0)//12000*12000,N0+(y-N0)//12000*12000))
    print('Verified',empty,'empty source files across',len(rebuild),'blocks',flush=True)
    if args.refresh:
        for e,n in sorted(rebuild):
            if ready(e,n):ground(e,n,force=True)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--tiles',type=Path,default=WORK/'region.json')
    p.add_argument('--refresh',action='store_true',help='Regenerate any affected terrain blocks')
    check(p.parse_args())
