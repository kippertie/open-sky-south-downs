"""Recover WCS responses missing interior parts of a source tile.

Run after collector and audit.py. Each candidate gets one independent
request. Accepted repairs preserve all existing elevations exactly.
"""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import numpy as np
import rasterio
from collect import get, wait_turn, validate, atomic_json
from ground import ready, ground
from heights import check_grid, path_for, valid, E0, N0
from skyline import CACHE


def raster(p,x,y):
    with rasterio.open(p) as src:
        check_grid(src,x,y)
        a=src.read(1)
        ok=valid(a)
        if src.nodata is not None:ok&=a!=src.nodata
        if not a.any():ok.fill(False)
    return a,ok


def refresh(folder,band,x,y):
    root=CACHE/'elevation'
    p=path_for(root,band,x,y)
    before=json.loads(p.with_suffix('.json').read_text())
    initial=validate(p,band,x,y)
    if initial['sha256']!=before['sha256'] or initial['url']!=before['url']:
        raise IOError('Source changed before recovery')
    folder.mkdir(exist_ok=True,parents=True)
    print('Rechecking',p.name,flush=True)
    try:
        how,after=get(folder,band,x,y,1,True)
    except Exception:
        wait_turn()
        raise
    print(how,'prior',before['valid'],'replacement',after['valid'],flush=True)
    incoming=folder/p.name
    a,ok=raster(p,x,y)
    b,avail=raster(incoming,x,y)
    if (ok&~avail).any() or not np.array_equal(a[ok],b[ok]):
        raise ValueError(f'Changed valid samples at {p.name}. Inspect both records.')
    result=dict(band=band,x=x,y=y,old=before['sha256'],new=after['sha256'],
                recovered=int((avail&~ok).sum()),retrieved=after.get('retrieved_utc'))
    if result['recovered']>0:
        old=folder/'original'
        old.mkdir(exist_ok=True)
        if not (old/p.name).exists():
            shutil.copy2(p,old/p.name)
            shutil.copy2(p.with_suffix('.json'),old/p.with_suffix('.json').name)
        incoming.replace(p)
        incoming.with_suffix('.json').replace(p.with_suffix('.json'))
        e=E0+((x-E0)//12000)*12000
        n=N0+((y-N0)//12000)*12000
        if ready(e,n):
            ground(e,n,force=True)
            result['regenerated']=[e,n]
    atomic_json(folder/('report-'+p.stem+'.json'),result)
    print(result,flush=True)
    return result


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("band",choices=('dtm','first'))
    p.add_argument("x",type=int)
    p.add_argument("y",type=int)
    a=p.parse_args()
    refresh(CACHE/'elevation'/'validation',a.band,a.x,a.y)
