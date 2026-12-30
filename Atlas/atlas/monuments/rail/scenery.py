"""Register station furniture on the same land surface used by the glider."""
from .survey import collect,Deck,Roof
from .platform import ramp,circle_out
from .halls import hall
from .structures import signal,corfe,awning,shelter
from ..model import Model,SRC
from ..region import verify
from collections import Counter
from pathlib import Path
import time,sys,shapely as sh,json,argparse,zlib,numpy as np
TARGET=SRC/'monuments'/'stations'
def bake(final=False):
    reports,register,track=collect(final)
    m=Model();stats=Counter();exclude=set()
    decks=[p for p in reports if isinstance(p,Deck)]
    roofs=[p for p in reports if isinstance(p,Roof)]
    from .overpass import search,bridge,landings
    platforms=sh.STRtree([q.poly for q in decks])
    covers=sh.STRtree([r.poly for r in roofs if r.feature.kind=='canopy'])
    spans=list(search(decks,platforms,track,final))
    # Reserve the stair landing before spacing lights and station seats.
    avoid=sh.STRtree([r.poly for r in roofs]+[q for item in spans for q in landings(item)])
    # Local deduplication grid for both sides of island platforms.
    from collections import defaultdict
    lights=defaultdict(list)
    for i,v in enumerate(decks):
        key=tuple(round(n/1200)for n in v.xy[0])
        ramp(m,v,avoid,lights[key],stats)
        if i%500==499:print('Raised',i+1,m.tris,flush=True)
    for r in roofs:
        f=r.feature
        if f.kind=='signal_box':used=signal(m,r,stats)
        elif f.kind=='shelter':used=shelter(m,r,stats)
        elif f.kind=='canopy':used=awning(m,r,platforms,stats)
        elif f.kind=='turntable':used=circle_out(m,r,stats)
        elif f.uid=='w339695108':used=corfe(m,r,stats)
        elif f.kind=='station_building':used=hall(m,r,platforms,covers,stats)
        else:continue
        if used:exclude.add(f.uid)
    structures=sh.STRtree([v.poly for v in roofs if v.feature.kind!='canopy'])
    for item in spans:
        if not final:print('Overpass',item[0],tuple(round(z)for z in item[1]),round(item[4]-item[3],2),flush=True)
        bridge(m,item,structures,stats)
    from .lineside import stations,furniture
    furniture(m,stations(final,track,platforms,structures),stats)
    dest=TARGET if final else TARGET.with_name('stations_trial')
    m.save(dest)
    counts=verify(dest/'Index.bin')
    (dest/'exclude.json').write_text(json.dumps(sorted(exclude)))
    result=dict(totals=dict(stats),terrain=dict(register),geometry=counts,final=final)
    (dest/'report.json').write_text(json.dumps(result,indent=1))
    print('Railway',result,flush=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--final',action='store_true')
    a=p.parse_args();bake(a.final)
