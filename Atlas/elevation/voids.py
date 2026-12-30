"""Detect missing inland samples and rectangular source omissions.

Screen both native 5 m interiors and 80 m margins. The dry-land diagnostic
is approximate, using OS Terrain 50 strictly above 0.5 m. A low tidal flat
can be below that threshold, and standing inland water can be above it.
Independent neighbour comparisons and exact source-tile boundaries are
checked irrespective of elevation. Run audit.py for complete pixel hashes.
"""
import argparse
import json
from pathlib import Path
import time

import numpy as np
import rasterio
from rasterio.windows import Window

from collect import atomic_json,blocks
from heights import BANDS,STEP,PAD,RES,PX,blank_panel,check_grid,path_for,valid
from repair import raster
from skyline import CACHE,WORK,Far

R=PAD//RES
CORE=np.s_[R:-R,R:-R]
TILE=5000


def compare(root,x,y,kind,values,ok,cells):
    # A source problem on an outer 80 m strip can affect a 10 m seam
    # without leaving missing cells in this file's nominal 6 km interior.
    missing,changed=0,0
    for dx,dy in ((STEP,0),(-STEP,0),(0,STEP),(0,-STEP)):
        if (x+dx,y+dy) not in cells:continue
        other=path_for(root,kind,x+dx,y+dy)
        if not other.with_suffix('.json').exists():continue
        if blank_panel(json.loads(other.with_suffix('.json').read_text())):continue
        i=PX-2*R if dx<0 else 0
        j=PX-2*R if dy>0 else 0
        u=PX-2*R if dx>0 else 0
        v=PX-2*R if dy<0 else 0
        w,h=(2*R,PX) if dx else (PX,2*R)
        region=np.s_[v:v+h,u:u+w]
        with rasterio.open(other) as src:
            check_grid(src,x+dx,y+dy)
            b=src.read(1,window=Window(i,j,w,h))
            match=valid(b)
            if src.nodata is not None:match&=b!=src.nodata
        missing+=int((match&~ok[region]).sum())
        changed+=int((match&ok[region]&(b!=values[region])).sum())
    return missing,changed


def inspect(root,x,y,kind,far,cells,records):
    p=path_for(root,kind,x,y)
    values,ok=raster(p,x,y)
    other='first' if kind=='dtm' else 'dtm'
    _,second=raster(path_for(root,other,x,y),x,y)
    available,changed=compare(root,x,y,kind,values,ok,cells)
    xs=x-PAD+RES*np.arange(PX)
    ys=y-PAD+RES*np.arange(PX-1,-1,-1)
    u,v=np.where(~ok)
    high=np.zeros(ok.shape,bool)
    high[u,v]=far.sample(xs[v]+RES//2,ys[u]+RES//2)>5.
    # Inspect every distinct source-square intersection including entire
    # missing 5 km tiles that lie clear of the replicated outer edges.
    rectangular=[]
    for e in np.unique(xs//TILE*TILE):
        ix=np.flatnonzero((xs>=e)&(xs<e+TILE))
        for n in np.unique(ys//TILE*TILE):
            iy=np.flatnonzero((ys>=n)&(ys<n+TILE))
            z=np.s_[iy[0]:iy[-1]+1,ix[0]:ix[-1]+1]
            if ok[z].any():continue
            plausible=int(second[z].sum())
            dry=int(high[z].sum())
            if plausible or dry:
                rectangular.append([int(e),int(n),int(ok[z].size),plausible,dry])
    tag=root/'validation'/('report-'+p.stem+'.json')
    record=records[kind]
    rechecked=tag.exists() and json.loads(tag.read_text()).get('new')==record['sha256']
    miss=int((~ok[CORE]).sum())
    dry=int(high[CORE].sum())
    reason=[]
    if available:reason.append('missing at replicated edge')
    if blank_panel(record) and high.any():reason.append('zero response over potential land')
    # At sea the DTM can contain a low tidal surface even where the
    # first-return survey has no coverage. Separate those from dry land.
    if any(other>0 and land>0 for e,n,size,other,land in rectangular):
        reason.append('complete inland source-square omission in one band')
    if changed:reason.append('changed valid samples')
    if miss>0:
        vv,uu=np.where(~ok[CORE])
        box=int((vv.max()-vv.min()+1)*(uu.max()-uu.min()+1))
        if miss==box and dry>500 and (second[CORE]&~ok[CORE]).any():
            reason.append('rectangular inland gap')
    return dict(band=kind,x=x,y=y,missing=miss,dry=dry,dry_both_missing=int((high[CORE]&~second[CORE]).sum()),
                halo_missing=int((~ok).sum())-miss,complete_missing_intersections=rectangular,
                neighbour_has=available,disagreement=changed,rechecked=rechecked,reason=reason)


def scan(args,far,cache):
    root=CACHE/'elevation'
    cells=set(blocks(args))
    checked=0
    items=[]
    for x,y in sorted(cells):
        names={k:path_for(root,k,x,y).with_suffix('.json') for k in BANDS}
        if not all(f.exists() for f in names.values()):continue
        checked+=1
        rec={k:json.loads(f.read_text()) for k,f in names.items()}
        for k in BANDS:
            if rec[k]['valid']==PX**2 and not blank_panel(rec[k]):continue
            stamps=tuple((path_for(root,k,x+dx,y+dy).with_suffix('.json').stat().st_mtime_ns
                          if path_for(root,k,x+dx,y+dy).with_suffix('.json').exists() else None)
                         for dx,dy in [(STEP,0),(-STEP,0),(0,STEP),(0,-STEP)])
            key=x,y,k,rec['first']['sha256'],rec['dtm']['sha256'],stamps
            if key not in cache:
                cache[key]=inspect(root,x,y,k,far,cells,rec)
            items.append(cache[key])
    items.sort(key=lambda d:(d['x'],d['y'],d['band']))
    todo=[[d['band'],d['x'],d['y']] for d in items if d['reason'] and not d['rechecked']]
    unresolved=[d for d in items if d['neighbour_has'] or d['disagreement']]
    state=dict(checked=checked,requested=len(cells),partial_files=len(items),review=todo,
               overlap_errors=len(unresolved),details=items)
    for kind in BANDS:
        state[kind]={k:sum(d[k] for d in items if d['band']==kind)
                     for k in ('missing','dry','dry_both_missing','halo_missing','neighbour_has','disagreement')}
    atomic_json(args.out,state)
    print(time.strftime('%Y-%m-%d %H:%M:%S'),checked,'/',len(cells),'pairs,',len(items),'partial files,',
          len(unresolved),'inconsistent overlaps,','review',todo,flush=True)
    return checked==len(cells),bool(todo or unresolved)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--tiles',type=Path,default=WORK/'region.json')
    p.add_argument('--out',type=Path,default=Path('voids.json'))
    p.add_argument('--watch',type=int,default=0)
    opts=p.parse_args()
    cache={}
    far=Far()
    while True:
        done,issues=scan(opts,far,cache)
        if done or not opts.watch:raise SystemExit(int(issues or not done))
        time.sleep(opts.watch)
