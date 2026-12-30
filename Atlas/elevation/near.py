"""Acquire small 1 m EA landmark crops. Run while the regional collector is idle."""
import argparse
import json
import hashlib
import time
import re
from datetime import datetime,timezone
from pathlib import Path

import requests
import rasterio
import numpy as np
from collect import LAYERS,wait_turn,retry_after,atomic_json
from heights import valid

HERE=Path(__file__).resolve().parent
WORK=HERE.parent


def ask(session,folder,name,bounds,kind):
    west,south,east,north=map(int,bounds)
    width,height=east-west,north-south
    if not (0<width<=1200 and 0<height<=1200):raise ValueError(bounds)
    layer,key=LAYERS[kind]
    url=(f"https://environment.data.gov.uk/spatialdata/lidar-composite-{layer}-1m/wcs?"
         f"request=GetCoverage&service=WCS&version=2.0.1&coverageId={key}"
         f"&subset=E({west},{east})&subset=N({south},{north})&format=image%2Ftiff")
    folder.mkdir(exist_ok=True,parents=True)
    if not name.replace('_','').replace('-','').isalnum():raise ValueError(name)
    fn=folder/f"{name}-{kind}.tif"
    meta=fn.with_suffix('.json')
    if fn.exists() and meta.exists():
        old=json.loads(meta.read_text())
        if old.get('url')==url and old.get('sha256')==hashlib.sha256(fn.read_bytes()).hexdigest():
            print('cached',fn.name,flush=True)
            return
    tmp=fn.with_suffix('.part')
    wait_turn()
    print(datetime.now().isoformat(timespec='seconds'),'request',name,kind,flush=True)
    with session.get(url,timeout=(12,45),stream=True) as r:
        if r.status_code in (429,503):
            d=max(110.,retry_after(r.headers.get('Retry-After')))
            print('Service back-off',d,flush=True)
            time.sleep(d)
            raise RuntimeError("Service requested backoff, cancel remaining landmarks")
        r.raise_for_status()
        if 'tif' not in r.headers.get('Content-Type','').lower():
            raise IOError(next(r.iter_content(400),b'').decode(errors='replace'))
        with tmp.open('wb') as f:
            for chunk in r.iter_content(131072):
                f.write(chunk)
                if f.tell()>25*1024**2:raise IOError('Oversize response')
    with rasterio.open(tmp) as src:
        if (src.count!=1 or src.shape!=(height,width) or src.crs.to_epsg()!=27700 or
            not src.transform.almost_equals(rasterio.Affine(1,0,west,0,-1,north),precision=1e-6)):
            raise ValueError(f'Unexpected landmark geometry: {src.profile}')
        a=src.read(1)
        good=valid(a)&(a!=src.nodata)
        if not good.any():raise ValueError('No valid cells')
    record=dict(name=name,bounds=bounds,band=kind,url=url,bytes=tmp.stat().st_size,
                sha256=hashlib.sha256(tmp.read_bytes()).hexdigest(),valid=int(good.sum()),
                minimum=float(np.min(a[good])),maximum=float(np.max(a[good])),
                retrieved_utc=datetime.now(timezone.utc).isoformat(timespec='seconds'))
    tmp.replace(fn)
    atomic_json(meta,record)
    print('saved',fn.name,record['minimum'],record['maximum'],record['valid'],flush=True)


def run(args):
    pause=HERE/'landmarks.running'
    if args.waiting_for:
        pause.touch()
        while not re.search(r'Summary \d+ good .* \d+ failed',args.waiting_for.read_text()[-4096:]):
            if time.time()-args.waiting_for.stat().st_mtime>1200:raise TimeoutError("Regional collector stalled")
            pause.touch()
            time.sleep(15)
        time.sleep(7)
    with requests.Session() as session:
        session.headers['User-Agent']='OpenSkyScenery/1.0 (offline terrain build)'
        jobs=json.loads(args.jobs.read_text())
        errors=[]
        for directory,locations in jobs.items():
            out=(WORK/directory).resolve()
            if not out.is_relative_to(WORK):raise ValueError("Output outside workspace")
            for name,bounds in locations.items():
                for band in ('dtm','first'):
                    if args.waiting_for:pause.touch()
                    try:ask(session,out,name,bounds,band)
                    except (OSError,requests.RequestException,ValueError) as err:
                        errors.append((name,band))
                        print('ERROR',name,band,repr(err),flush=True)
        if errors:raise SystemExit(f'Failed landmark requests {errors}')


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("jobs",type=Path)
    p.add_argument("--waiting-for",type=Path)
    a=p.parse_args()
    try:run(a)
    finally:
        if a.waiting_for:
            time.sleep(8)
            (HERE/'landmarks.running').unlink(missing_ok=True)
