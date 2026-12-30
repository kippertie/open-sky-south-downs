"""Fetch 20 m cloud-optimised GeoTIFF overviews and classification.
Read only the static COG prefix containing the reduced-resolution pyramid.
No partial source is ever treated as the 10 m original."""
from fetch import fetch,href,stamp
from pathlib import Path
from rasterio.transform import Affine
from rasterio.enums import Resampling
import rasterio as rio
import concurrent.futures as cf
import subprocess,hashlib,json,sys,time
import numpy as np

def get(job):
    root,name=job
    folder=root/'ortho';folder.mkdir(exist_ok=True)
    prefix=folder/(name+'.prefix')
    path=folder/(name+'-TCI.tif')
    meta=path.with_suffix('.json')
    fetch((root,name,'SCL'))
    if path.exists() and meta.exists():return
    url=href(name,'TCI')
    for limit in [72,84,100,126,144]:
        stamp('overview',name,limit)
        size=prefix.stat().st_size if prefix.exists() else 0
        if size<limit*1024**2:
            p=subprocess.Popen(['curl','--fail','--silent','--show-error','--connect-timeout','25','--max-time','900','--range',f'{size}-{limit*1024**2-1}',url],stdout=prefix.open('ab'))
            if p.wait()!=0:time.sleep(2);continue
        try:
            with rio.open(prefix) as d:
                if 2 not in d.overviews(1) or d.width!=10980:raise ValueError('Need COG pyramid')
                rgb=d.read(out_shape=(3,5490,5490),resampling=Resampling.nearest)
                if rgb.max()<20:raise ValueError('No imagery')
                info=dict(id=name,source=url,bytes_transferred=prefix.stat().st_size,spacing=20,epsg=d.crs.to_epsg(),bbox=list(d.bounds))
                tmp=path.with_suffix('.part.tif')
                with rio.open(tmp,'w',driver='GTiff',crs=d.crs,transform=d.transform*Affine.scale(2),width=5490,height=5490,count=3,dtype='uint8',tiled=True,compress='deflate',predictor=2,zlevel=2) as dst:
                    dst.write(rgb)
                    dst.update_tags(credit='Contains modified Copernicus Sentinel data '+name[10:14]+'.',source=url)
            with rio.open(tmp) as d:
                if not np.array_equal(d.read(),rgb):raise ValueError('Overview verification failed')
            with tmp.open('rb') as f:info['sha256']=hashlib.file_digest(f,'sha256').hexdigest()
            tmp.replace(path)
            meta.write_text(json.dumps(info)+'\n')
            # Retain the verified overview and manifest, not the temporary partial response.
            prefix.unlink()
            stamp('done',name,info['bytes_transferred'])
            return
        except Exception as e:stamp('retry',name,str(e))
    raise RuntimeError(name)

if __name__=='__main__':
    root=Path(sys.argv[1])
    names=Path(sys.argv[2]).read_text().splitlines()
    failed=[]
    with cf.ThreadPoolExecutor(int(sys.argv[3])) as pool:
        for fut in cf.as_completed(pool.submit(get,(root,n)) for n in names):
            if fut.exception():failed.append(str(fut.exception()))
    if failed:raise RuntimeError(str(failed))
