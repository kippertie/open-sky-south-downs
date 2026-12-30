"""Fill qualifying EA border gaps with native Welsh Government LiDAR.

DataMapWales 1 m DTM and DSM, 32-bit COGs.
https://datamap.gov.wales/maps/lidar-data-download/
Contains public sector information licensed under the Open Government
Licence v3.0. https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/

The source COGs are accessed remotely by byte ranges. Never save national
files. Only aggregate 5 m samples inside the requested border windows.
"""
import argparse
import contextlib
from datetime import datetime,timezone
import hashlib
import json
from pathlib import Path
import time

import numpy as np
import requests
import rasterio
from rasterio.windows import from_bounds

from collect import atomic_json
from ground import ground
from heights import BANDS,PAD,PX,RES,STEP,Heights,check_grid,path_for,valid
from repair import raster
from skyline import CACHE,WORK,PACK,Far

ROOT=CACHE/'elevation'
OUT=ROOT/'wales'
URLS={k:f'https://dmwproductionblob.blob.core.windows.net/cogs/lidar/wales_{t}_32bit_cog.tif'
      for k,t in zip(BANDS,('dtm','dsm'))}
BOUNDS=164993,164000,356000,397000
CORE=np.s_[PAD//RES:-PAD//RES,PAD//RES:-PAD//RES]
NODATA=-9999.


def intersects(x,y):
    a,b,c,d=BOUNDS
    return x-PAD<c and y-PAD<d and x+STEP+PAD>a and y+STEP+PAD>b


def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()


class Survey:
    def __init__(self):
        self.stack=contextlib.ExitStack()
        self.sources={}
        self.meta={}

    def open(self):
        if self.sources:return
        self.stack.enter_context(rasterio.Env(
            GDAL_DISABLE_READDIR_ON_OPEN='EMPTY_DIR',GDAL_HTTP_MULTIRANGE='SERIAL',
            GDAL_HTTP_CONNECTTIMEOUT=20,GDAL_HTTP_TIMEOUT=90,GDAL_HTTP_MAX_RETRY=3))
        for kind,url in URLS.items():
            with requests.get(url,headers={'Range':'bytes=0-4095'},stream=True,timeout=30) as r:
                if r.status_code!=206:raise ValueError('DataMapWales byte ranges unavailable')
                self.meta[kind]=dict(url=url,etag=r.headers.get('ETag'),
                                     last_modified=r.headers.get('Last-Modified'))
            src=self.stack.enter_context(rasterio.open('/vsicurl/'+url))
            if (src.count!=1 or src.dtypes!=('float32',) or src.res!=(1.,1.) or
                src.crs.to_epsg()!=27700 or tuple(src.bounds)!=BOUNDS or
                src.transform.a!=1. or src.transform.e!=-1.):
                raise ValueError(f'Unexpected Welsh Government grid for {kind}')
            self.sources[kind]=src

    def close(self):
        self.stack.close()

    def sample(self,kind,west,north,row,col,h,w):
        src=self.sources[kind]
        out=np.full((PX,PX),NODATA,'<f4')
        # A 5 m pixel is the arithmetic mean of its valid 1 m samples.
        # Require a majority. Work in strips to bound temporary memory.
        for y in range(row,row+h,160):
            n=min(160,row+h-y)
            left=west+col*RES
            top=north-y*RES
            window=from_bounds(left,top-n*RES,left+w*RES,top,src.transform)
            a=src.read(1,window=window)
            if a.shape!=(n*RES,w*RES):raise ValueError('Short Welsh Government raster read')
            valid_pixels=valid(a)
            if src.nodata is not None:valid_pixels&=a!=src.nodata
            a[~valid_pixels]=0.
            shape=(n,RES,w,RES)
            count=valid_pixels.reshape(shape).sum(axis=(1,3))
            total=a.reshape(shape).sum(axis=(1,3),dtype=np.float64)
            out[y:y+n,col:col+w]=np.where(count>=13,total/np.maximum(count,1),NODATA)
        return out


def publish(x,y,kind,values):
    dest=path_for(OUT,kind,x,y)
    tmp=dest.with_suffix('.partial')
    with rasterio.open(tmp,'w',driver='GTiff',dtype='float32',height=PX,width=PX,count=1,
                       transform=rasterio.Affine(5,0,x-PAD,0,-5,y+STEP+PAD),
                       crs='EPSG:27700',tiled=True,compress='deflate',predictor=3,nodata=NODATA) as f:
        f.write(values,1)
    with rasterio.open(tmp) as src:
        check_grid(src,x,y)
        if not np.array_equal(src.read(1),values):raise ValueError(f'Bad Welsh tile {x} {y}')
    tmp.replace(dest)
    return digest(dest)


def prepare(x,y,far,survey):
    meta={k:json.loads(path_for(ROOT,k,x,y).with_suffix('.json').read_text()) for k in BANDS}
    if all(s['valid']==PX**2 for s in meta.values()):return None
    original={k:meta[k]['sha256'] for k in BANDS}
    record=OUT/f'{x}-{y}.json'
    if record.exists():
        old=json.loads(record.read_text())
        if (old['original']==original and
            all(digest(path_for(OUT,k,x,y))==v for k,v in old['sha256'].items())):
            return old
    dtm,ok=raster(path_for(ROOT,'dtm',x,y),x,y)
    first,top=raster(path_for(ROOT,'first',x,y),x,y)
    west,north=x-PAD,y+STEP+PAD
    xs=west+RES*np.arange(PX)
    ys=north-RES*(1+np.arange(PX))
    a,b,c,d=BOUNDS
    eligible=((xs>=a)&(xs+RES<=c))[None,:]&((ys>=b)&(ys+RES<=d))[:,None]
    row,col=np.where(eligible&~(ok&top))
    if not len(row):return None
    use=far.sample(xs[col]+2,ys[row]+2)>5.
    need=np.zeros_like(ok)
    need[row[use],col[use]]=True
    if not need.any():return None
    row,col=np.where(need)
    # Include an overlap for independent comparison of collocated ground.
    j,i=np.where(eligible)
    y0,y1=max(int(j.min()),int(row.min())-48),min(int(j.max())+1,int(row.max())+49)
    x0,x1=max(int(i.min()),int(col.min())-48),min(int(i.max())+1,int(col.max())+49)
    print('Sampling',x,y,(x1-x0)*RES,'x',(y1-y0)*RES,'m',int(need.sum()),'potential gaps',flush=True)
    survey.open()
    wd,ws=[survey.sample(k,west,north,y0,x0,y1-y0,x1-x0) for k in BANDS]
    dvalid=valid(wd)
    pair=dvalid&valid(ws)
    overlap=ok&dvalid
    dif=(wd[overlap]-dtm[overlap]).astype(np.float64)
    quality=dict(samples=len(dif))
    if len(dif):
        quality.update(bias=float(np.median(dif)),abs95=float(np.percentile(np.abs(dif),95)))
    fill=need&~ok&dvalid
    canopy=need&~(ok&top)&pair
    print('Coverage',int(fill[CORE].sum()),'terrain and',int(canopy[CORE].sum()),
          'paired surface samples, comparison',quality,flush=True)
    if len(dif)>1000 and abs(quality['bias'])>2.:
        raise ValueError('Ground mismatch exceeds two metres. Inspect source datum.')
    wd[~(fill|canopy)]=NODATA
    ws[~canopy]=NODATA
    sha={k:publish(x,y,k,v) for k,v in zip(BANDS,(wd,ws))}
    result=dict(x=x,y=y,original=original,urls=survey.meta,sha256=sha,overlap=quality,
                terrain=int(fill[CORE].sum()),paired=int(canopy[CORE].sum()),
                useful=bool(fill.any() or canopy.any()),
                utc=datetime.now(timezone.utc).isoformat(timespec='seconds'))
    atomic_json(record,result)
    return result


def verify():
    cells=json.loads((WORK/'region.json').read_text())
    wanted={(e+i,n+j) for e,n in cells for i in (0,STEP) for j in (0,STEP)}
    original=Heights(ROOT,supplements=False)
    combined=Heights(ROOT)
    width=2*PAD//RES
    def panel(x,y,reader):
        return reader.read(x-PAD,y-PAD,STEP+2*PAD,STEP+2*PAD)
    pairs=terrain=surface=joins=0
    for x,y in sorted(wanted):
        path=OUT/f'{x}-{y}.json'
        if not path.exists():continue
        rec=json.loads(path.read_text())
        for kind in BANDS:
            if (digest(path_for(OUT,kind,x,y))!=rec['sha256'][kind] or
                digest(path_for(ROOT,kind,x,y))!=rec['original'][kind]):
                raise ValueError(f'Changed input at {x}, {y}. Regenerate Welsh supplement.')
        a,b,valid_a=panel(x,y,original)
        c,d,valid_c=panel(x,y,combined)
        old_pair=valid_a&np.isfinite(b)
        if not np.array_equal(a[valid_a],c[valid_a]) or not np.array_equal(b[old_pair],d[old_pair]):
            raise ValueError(f'Existing survey altered at {x}, {y}')
        td=int((valid_c&~valid_a)[CORE].sum())
        sd=int((valid_c&np.isfinite(d)&~old_pair)[CORE].sum())
        if td!=rec['terrain'] or sd<rec['paired']:
            raise ValueError(f'Incorrect supplementary counts at {x}, {y}')
        pairs+=1;terrain+=td;surface+=sd
        for dx,dy,here,there in (
            (STEP,0,np.s_[:,-width:],np.s_[:,:width]),(-STEP,0,np.s_[:,:width],np.s_[:,-width:]),
            (0,STEP,np.s_[-width:,:],np.s_[:width,:]),(0,-STEP,np.s_[:width,:],np.s_[-width:,:])):
            if (x+dx,y+dy) not in wanted:continue
            if not all(path_for(ROOT,k,x+dx,y+dy).is_file() for k in BANDS):continue
            u,v,_=panel(x+dx,y+dy,combined)
            if (not np.array_equal(c[here],u[there],equal_nan=True) or
                not np.array_equal(d[here],v[there],equal_nan=True)):
                raise ValueError(f'Inconsistent supplementary strip at {x}, {y} to {x+dx}, {y+dy}')
            joins+=1
    print('Verified',pairs,'Welsh panels and',joins,'directed edges,',terrain,
          'new ground samples and',surface,'new paired samples.',flush=True)


def run(opts):
    OUT.mkdir(exist_ok=True,parents=True)
    cells=json.loads((WORK/'region.json').read_text())
    queue=[(e,n) for e,n in cells if any(intersects(e+i,n+j)
                              for i in (0,STEP) for j in (0,STEP))]
    far=Far()
    done=set()
    details={}
    blocks=[]
    while True:
        survey=Survey()
        try:
            for e,n in queue:
                if (e,n) in done:continue
                target=PACK/f'{e}_{n}.dtm'
                if not target.is_file() or (opts.watch and time.time()-target.stat().st_mtime<3.):continue
                changed=False
                for i in (0,STEP):
                    for j in (0,STEP):
                        x=e+i;y=n+j
                        if not intersects(x,y):continue
                        report=prepare(x,y,far,survey)
                        if report:
                            details[x,y]=report
                            stamp=(OUT/f'{x}-{y}.json').stat().st_mtime_ns
                            if report['useful'] and (stamp>=target.stat().st_mtime_ns or opts.force):
                                changed=True
                if changed and not opts.survey_only:
                    ground(e,n,force=True)
                    blocks.append([e,n])
                done.add((e,n))
        finally:survey.close()
        report=dict(blocks_checked=len(done),requested=len(queue),tiles=len(details),
                    dtm=sum(d['terrain'] for d in details.values()),paired=sum(d['paired'] for d in details.values()),
                    rebuilt=blocks,details=list(details.values()))
        atomic_json(opts.out,report)
        print(time.strftime('%Y-%m-%d %H:%M:%S'),len(done),'/',len(queue),'blocks checked,',
              len(blocks),'regenerated,',report['dtm'],'terrain and',report['paired'],'surface samples',flush=True)
        if len(done)==len(queue):break
        if not opts.watch:
            if opts.survey_only:break
            raise SystemExit(f'Pending {len(queue)-len(done)} terrain blocks in the Welsh coverage window')
        time.sleep(opts.watch)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--watch',type=int,default=0)
    p.add_argument('--force',action='store_true')
    p.add_argument('--survey-only',action='store_true')
    p.add_argument('--verify',action='store_true',help='Verify existing output without network access')
    p.add_argument('--out',type=Path,default=Path('wales.json'))
    opts=p.parse_args()
    if opts.verify:verify()
    else:run(opts)
