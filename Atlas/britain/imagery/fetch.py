"""Download selected open Sentinel-2 COGs with bounded concurrency and restartable partials.

Usage with scenes.txt containing e.g. S2B_30UXB_20240729_0_L2A on each line:
    python fetch.py CACHE scenes.txt --jobs 3
Selections are from https://earth-search.aws.element84.com/v1/collections/sentinel-2-l2a.
All raw scenes remain outside the distributed app. Contains modified Copernicus Sentinel data 2023, 2024 and 2025.
"""
from pathlib import Path
import json,sys,time,hashlib,subprocess,argparse,re,concurrent.futures as cf
import rasterio as rio
def href(name,layer):
    platform,tile,date,n,level = name.split('_')
    if not re.fullmatch(r'S2[ABC]_[23][019][UV][A-Z]{2}_202[3456]\d{4}_\d_L2A',name): raise ValueError(name)
    return f'https://sentinel-cogs.s3.us-west-2.amazonaws.com/sentinel-s2-l2a-cogs/{tile[:2]}/{tile[2]}/{tile[3:]}/{date[:4]}/{int(date[4:6])}/{name}/{layer}.tif'

def stamp(*args): print(time.strftime('%F %T'),*args,flush=True)
def fetch(args):
    root,name,layer=args
    raw=root/'raw'
    path=raw/(name+'-'+layer+'.tif')
    url=href(name,layer)
    part=path.with_suffix('.tif.part')
    meta=path.with_suffix('.json')
    if meta.is_file() and path.is_file() and path.stat().st_size==json.loads(meta.read_text())['size']: return
    stamp('start',name,layer)
    for attempt in range(6):
        if not path.exists():
            p=subprocess.run(['curl','-fSs','--connect-timeout','30','--speed-limit','25000','--speed-time','90','--max-time','1800','-C','-','-o',str(part),url])
            if p.returncode and p.returncode not in (33,):
                stamp('retry',name,layer,attempt,p.returncode)
                time.sleep(3+attempt*3);continue
            item=part
        else: item=path
        try:
            with rio.Env(GDAL_CACHEMAX=64*1024*1024), rio.open(item) as src:
                assert src.width==src.height==(10980 if layer=='TCI' else 5490)
                assert src.count==(3 if layer=='TCI' else 1)
                assert src.dtypes[0]=='uint8'
                for _,w in src.block_windows(1):src.read(window=w)
                info=dict(source=url,id=name,layer=layer,size=item.stat().st_size,epsg=src.crs.to_epsg(),bbox=list(src.bounds))
            with item.open('rb') as stream: info['sha256']=hashlib.file_digest(stream,'sha256').hexdigest()
            if item==part: part.replace(path)
            tmp=meta.with_suffix('.json.tmp');tmp.write_text(json.dumps(info)+'\n');tmp.replace(meta)
            stamp('ready',name,layer,info['size'])
            return
        except Exception as e:
            stamp('retry invalid',name,layer,attempt,e)
            if item.exists(): item.replace(item.with_suffix('.invalid'))
            time.sleep(attempt+2)
    raise RuntimeError(url)
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path);p.add_argument('scenes',type=Path)
    p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--skip',nargs='*',default=[])
    args=p.parse_args()
    (args.root/'raw').mkdir(parents=True,exist_ok=True)
    names=[line.split()[0] for line in args.scenes.read_text().splitlines() if line and not line.startswith('#')]
    jobs=[(args.root,name,layer) for name in dict.fromkeys(names) for layer in ('SCL','TCI') if name+'-'+layer not in args.skip]
    failed=[]
    with cf.ThreadPoolExecutor(args.jobs) as pool:
        for fut in cf.as_completed(pool.submit(fetch,job) for job in jobs):
            try:fut.result()
            except Exception as e:failed.append(e)
    if failed:raise RuntimeError(str(failed))
if __name__=='__main__':main()
