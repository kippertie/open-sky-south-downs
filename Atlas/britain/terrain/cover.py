"""Build south-first 20 m categorical cover from OS OpenMap Local and Terrain 50."""
import argparse
import csv
import json
from pathlib import Path
import time
from zipfile import ZipFile

import cv2
import numpy as np

if __package__:
    from .fetch import lookup, MANIFEST
    from .raster import Grid
    from .build import digest, CREDIT
else:
    from fetch import lookup, MANIFEST
    from raster import Grid
    from build import digest, CREDIT

cv2.setNumThreads(1)
OSLETTERS='ABCDEFGHJKLMNOPQRSTUVWXYZ'
TYPES=['sea','land','woodland','buildings','road','railway','inland water','foreshore']
STEP=20
SIDE=5000


def sheet(x,y):
    i,j=x//100000,y//100000
    if not (0<=i<7 and 0<=j<14) or x%100000 or y%100000:
        raise ValueError((x,y))
    return ('SNH' if i<5 else 'TOJ')[j//5]+OSLETTERS[(4-j%5)*5+i%5]


def files(src, previous, item):
    z=lookup(src,previous,item['fileName'])
    if not z.exists() or z.stat().st_size != item['size']:
        raise IOError(f'Missing or incomplete archive {z}. Run fetch.py first.')
    code=item['area']
    layers={}
    with ZipFile(z) as archive:
        for name in archive.namelist():
            path=Path(name)
            if path.suffix.lower()=='.shp' and path.stem.startswith(code+'_'):
                layers[path.stem[3:]]='/vsizip/'+str(z.resolve())+'/'+name
    if not layers:
        raise ValueError(f'No shapefile layers in {z.name}')
    return layers


def build_square(x,y,valid,layers):
    i,j=x//50,y//50
    supplied=valid[j:j+2000:200,i:i+2000:200]
    if supplied.shape!=(10,10):
        raise ValueError(f'Grid extent mismatch at {x} {y}')
    blank = np.repeat(np.repeat(supplied==0,500,axis=0),500,axis=1)
    stats={}
    if not layers:
        if not blank.all():raise ValueError(f'No OS OpenMap archive for {x},{y}')
        return np.zeros((SIDE,SIDE),np.uint8),stats
    # TidalWater polygons may cross many 10 km cells and overlap between
    # neighbouring archives. Burn complete polygons with the sheet's exact
    # destination transform, letting GDAL clip them on the final grid.
    with Grid(x,y,STEP) as base:
        for name,code in [('Woodland',2),('Road',4),('Roundabout',4),
                          ('RailwayTrack',5),('SurfaceWater_Area',6),
                          ('TidalWater',8),('Foreshore',7)]:
            if name in layers:
                stats[name]=base.add(layers[name],code)
        out=base.array()
    stats['features_on_blank_cells']=int(np.count_nonzero((out>=2)&(out<=6)&blank))
    out[out==0]=1
    out[(out==8)|blank]=0
    # Buildings smaller than a 20 m cell are common in villages. Test 16
    # subcells rather than dilating every outline to all touched cells.
    buildings=[k for k in ('Building','Glasshouse','ImportantBuilding') if k in layers]
    if buildings:
        with Grid(x,y,5) as finer:
            for name in buildings:
                stats[name]=finer.add(layers[name],16)
            counts=cv2.resize(finer.array(),(SIDE,SIDE),interpolation=cv2.INTER_AREA)
        out[(counts>=2)&((out==1)|(out==2))]=3
    return out,stats


def run(args):
    valid=np.load(args.data/'t50-valid.npy',mmap_mode='r')
    h,w=valid.shape
    if h%2000 or w%2000:
        raise ValueError('This build needs whole 100 km sheets')
    out=args.data/'cover'
    out.mkdir(exist_ok=True)
    m=json.loads(args.manifest.read_bytes())
    available={v['area']:v for v in m['sheets']}
    sheets={sheet(x,y):(x,y) for y in range(0,h*50,100000) for x in range(0,w*50,100000)}
    preferred=['SZ','SU','NN','SW','SH','SP','SN','SE','NY','SM','NF','SY']
    order=[k for k in preferred if k in sheets]+[k for k in sheets if k not in preferred]
    start=time.monotonic()
    for k,code in enumerate(order):
        if args.only and code not in args.only:continue
        x,y=sheets[code]
        target=out/f'{x}_{y}.npy'
        report=out/f'{x}_{y}.json'
        if args.resume and report.is_file() and target.is_file():
            info=json.loads(report.read_bytes())
            if info['sha256']==digest(target):continue
        t=time.monotonic()
        layers=files(args.source,args.previous,available[code]) if code in available else {}
        grid,stats=build_square(x,y,valid,layers)
        counts=np.bincount(grid.ravel(),minlength=8)
        if len(counts)!=8 or counts.sum()!=SIDE**2:raise ValueError('Unexpected class')
        tmp=target.with_suffix('.part')
        with tmp.open('wb') as f:
            np.save(f,grid,allow_pickle=False)
        tmp.replace(target)
        info=dict(sheet=code,west=x,south=y,counts=counts.tolist(),stats=stats,
                  sha256=digest(target),acknowledgement=CREDIT)
        tmp.write_text(json.dumps(info,indent=1,ensure_ascii=False)+'\n')
        tmp.replace(report)
        print(f'{k+1}/{len(order)} {code} {target.name}: {counts.tolist()}',
              f'{time.monotonic()-t:.2f} s ({time.monotonic()-start:.1f} s total)',flush=True)
    if not args.only:
        rows=[]
        for code,(x,y) in sheets.items():
            info=json.loads((out/f'{x}_{y}.json').read_bytes())
            rows.append([code,x,y,*info['counts'],info['sha256']])
        with (args.data/'cover.csv').open('w',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(['sheet','e','n',*TYPES,'sha256'])
            writer.writerows(rows)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--previous',type=Path)
    p.add_argument('--manifest',type=Path,default=MANIFEST)
    p.add_argument('--only',nargs='+',help='Build selected grid letters for a test')
    p.add_argument('--resume',action='store_true')
    run(p.parse_args())
