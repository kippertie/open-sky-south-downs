"""Rebuild terrain in memory and compare every node with the finished tiles.

Coverage counts use unique 5 m cell centres outside the old L. They
include open sea within the simulation boundary. The dry-land diagnostic
uses OS Terrain 50 above 0.5 m, so it is a proxy rather than a coastline.
"""
import argparse
import hashlib
import json
from pathlib import Path
import time

import numpy as np
from collect import atomic_json
from ground import WORK,PACK,CACHE,surveyed,terrain50,ready
from heights import Heights,BANDS,PX,STEP,blank_panel,path_for

ROOT=CACHE/'elevation'


def legacy(x,y):
    return (x>=460000)&(y>=91800)&(((x<568000)&(y<132000))|((x<488800)&(y<152400)))


def calculate(e,n,p,inputs):
    original=np.fromfile(p,dtype='<i2').reshape(1201,1201)
    rebuilt,fill=surveyed(e,n)
    if not np.array_equal(rebuilt,original):
        errors=np.abs(original.astype('i4')-rebuilt)
        raise ValueError(f'{p.name} has {np.count_nonzero(errors)} changed nodes, maximum error {errors.max()} dm')
    ax=np.arange(0,12000,5,dtype=np.int64)+2
    x,y=e+ax,n+ax
    used=~legacy(x[None,:],y[:,None])
    narrow=first=high=high_first=0
    rec=[json.loads(name.read_text()) for name in inputs]
    if any(row['valid']!=PX**2 or blank_panel(row) for row in rec):
        d,s,ok=Heights(ROOT).read(e,n,12000,12000)
        gaps=used&~ok
        unpaired=used&~(ok&np.isfinite(s))
        narrow=int(gaps.sum())
        first=int(unpaired.sum())
        for j in range(0,2400,120):
            slab=np.s_[j:j+120,:]
            if not unpaired[slab].any():continue
            elevated=terrain50().sample(x[None,:],y[j:j+120,None])>5.
            high+=int((gaps[slab]&elevated).sum())
            high_first+=int((unpaired[slab]&elevated).sum())
    return dict(e=e,n=n,nodes=int(original.size),cells=int(used.sum()),missing_ground=narrow,
                missing_pair=first,dry_missing_ground=high,dry_missing_pair=high_first,
                pre_legacy_fill_nodes=fill,minimum_dm=int(original.min()),maximum_dm=int(original.max()),
                sha256=hashlib.sha256(original.tobytes()).hexdigest())


def verify(opts):
    cells=json.loads((WORK/'region.json').read_text())
    state={}
    if opts.cache and opts.cache.is_file():
        for line in opts.cache.read_text().splitlines():
            r=json.loads(line)
            state[r['e'],r['n']]=r
    complete={}
    while True:
        for e,n in cells:
            p=PACK/f'{e}_{n}.dtm'
            if not p.is_file() or not ready(e,n):continue
            inputs=[path_for(ROOT,k,e+i,n+j).with_suffix('.json')
                    for i in (0,STEP) for j in (0,STEP) for k in BANDS]
            if not all(t.is_file() for t in inputs):continue
            extra=[ROOT/'wales'/f'{e+i}-{n+j}.json' for i in (0,STEP) for j in (0,STEP)]
            stamps=[t.stat().st_mtime_ns if t.exists() else 0 for t in [p,*inputs,*extra]]
            old=state.get((e,n))
            if not old or old['stamps']!=stamps:
                r=calculate(e,n,p,inputs)
                r['stamps']=stamps
                if opts.cache:
                    with opts.cache.open('a') as f:f.write(json.dumps(r,separators=(',',':'))+'\n')
                state[e,n]=r
                if len(state)%25==0:print(time.strftime('%H:%M:%S'),len(state),'complete',flush=True)
            complete[e,n]=state[e,n]
        items=[complete[k] for k in sorted(complete)]
        sums={k:sum(row[k] for row in items) for k in
             ('nodes','cells','missing_ground','missing_pair','dry_missing_ground','dry_missing_pair','pre_legacy_fill_nodes')}
        sums.update(verified=len(items),requested=len(cells))
        if items:
            sums['minimum_dm']=min(v['minimum_dm'] for v in items)
            sums['maximum_dm']=max(v['maximum_dm'] for v in items)
        print(time.strftime('%Y-%m-%d %H:%M:%S'),sums,flush=True)
        atomic_json(opts.out,{**sums,'tiles':[{k:v for k,v in r.items() if k!='stamps'} for r in items]})
        if len(items)==len(cells):return
        if not opts.watch:raise SystemExit('Some terrain files are pending')
        time.sleep(opts.watch)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--out',type=Path,default=Path('terrain-report.json'))
    p.add_argument('--cache',type=Path,help='Optional incremental local audit log for a long build')
    p.add_argument('--watch',type=int,default=0)
    verify(p.parse_args())
