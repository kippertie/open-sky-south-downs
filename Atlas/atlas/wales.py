"""Fetch the complete Welsh LiDAR mosaics for a local national build. Restart safely by ETag.
Contains Welsh Government and NRW data, OGL v3.0 https://datamap.gov.wales/maps/lidar-data-download/"""
from pathlib import Path
import sys,hashlib,os,shutil,time,json,requests,base64
import rasterio as rio
from datetime import datetime,timezone
def get(path,url):
    path.parent.mkdir(exist_ok=True,parents=True)
    partial=path.with_suffix('.partial')
    state=path.with_suffix('.json')
    with requests.Session() as session:
        session.headers['User-Agent']='OpenSkyAtlas/1.0 (national scenery offline build)'
        r=session.head(url,timeout=(10,30))
        r.raise_for_status()
        tag=r.headers['ETag']
        length=int(r.headers['Content-Length'])
        print(path.name,tag,length,flush=True)
        if state.is_file():
            meta=json.loads(state.read_text())
            if meta['etag']!=tag:raise ValueError('Source changed, check local copy')
            if path.exists() and path.stat().st_size==length:return
        state.write_text(json.dumps(dict(url=url,etag=tag,bytes=length)))
        if not partial.exists():partial.touch()
        errors=0
        t=time.time()
        pos=start=partial.stat().st_size
        if shutil.disk_usage(partial).free<length-start+60*10**9:raise OSError('insufficient working space')
        while pos<length:
            end=min(pos+128*2**20,length)-1
            try:
                with session.get(url,headers={'Range':f'bytes={pos}-{end}','If-Match':tag},timeout=(20,120),stream=True) as r:
                    r.raise_for_status()
                    if r.status_code!=206 or r.headers.get('Content-Range')!=f'bytes {pos}-{end}/{length}': raise OSError('Bad geometry')
                    with partial.open('ab')as f:
                        for chunk in r.iter_content(1024**2):f.write(chunk)
                    if partial.stat().st_size!=end+1:raise OSError('Short response')
                pos=end+1
                print(datetime.now().isoformat(timespec='seconds'),path.stem,pos,round(100*pos/length,2),'%',round((pos-start)/1e6/(time.time()-t),2),'MB/s',flush=True)
                errors=0
            except (OSError,requests.RequestException) as exc:
                errors+=1
                if errors>=8:raise
                print('Retry',repr(exc),errors,flush=True)
                time.sleep(min(300,10*2**errors))
                pos=partial.stat().st_size
        with rio.open(partial) as src:
            print(src.bounds,src.res,src.crs)
            assert src.crs.to_epsg()==27700 and src.res==(1.,1.) and src.dtypes==('float32',)
        with partial.open('rb') as f:
            digest=hashlib.file_digest(f,'sha256').hexdigest()
        state.write_text(json.dumps(dict(url=url,etag=tag,bytes=length,sha256=digest,retrieved=datetime.now(timezone.utc).isoformat())))
        partial.replace(path)
if __name__=='__main__':
    for t in ['dtm','dsm']:
        get(Path(sys.argv[1])/f'wales_{t}.tif',f'https://dmwproductionblob.blob.core.windows.net/cogs/lidar/wales_{t}_32bit_cog.tif')
