"""Quarantine an isolated invalid sample in the phase 1 Scottish DSM.
The archival partial download is kept intact for validation. Only the
derived raster with an explicit no-data value is admitted to the cache.
"""
from pathlib import Path
import json,sys,hashlib
import rasterio
import numpy as np
from collect import rows,atomic_text,validate_native,invalid_elevations,check_header
def main(root):
    key='lidar/phase-1/dsm/27700/gridded/NN25_1M_DSM_PHASE1.tif'
    obj=next(i for i in rows(root/'inventory.csv') if i.key==key)
    rel='native/'+key
    dest=root/rel
    top=dest.with_suffix('.json')
    src=dest.with_suffix('.part.tif')
    if dest.exists() and top.exists():
        assert json.loads(top.read_bytes()).get('masked_invalid')==1
        return
    assert src.stat().st_size==obj.bytes and obj.etag=='5b0a47f0ae9d1c11b7f12edbccf31c86-16'
    bad=[]
    with rasterio.open(src) as r:
        check_header(r,obj)
        assert r.nodata==-9999.
        for _,win in r.block_windows(1):
            a=r.read(1,window=win,masked=True)
            m=invalid_elevations(a.data)&~np.ma.getmaskarray(a)
            for j,i in zip(*np.where(m)):bad.append((int(i+win.col_off),int(j+win.row_off),float(a[j,i])))
    assert bad==[(3440,5118,-999288.8125)],bad[:3]
    scratch=dest.with_suffix('.clean.tif')
    with rasterio.open(src) as r:
        profile=r.profile
        profile.update(compress='DEFLATE',predictor=3,tiled=True,blockxsize=256,blockysize=256)
        with rasterio.open(scratch,'w',**profile) as out:
            for _,win in r.block_windows(1):
                a=r.read(1,window=win)
                a[invalid_elevations(a)]=r.nodata
                out.write(a,1,window=win)
    meta=validate_native(scratch,obj,rel)
    different=0
    with rasterio.open(src) as a,rasterio.open(scratch) as b:
        assert a.transform==b.transform and a.crs==b.crs and b.nodata==a.nodata
        for _,win in a.block_windows(1):
            different+=int((a.read(1,window=win)!=b.read(1,window=win)).sum())
    assert different==1
    meta.update(masked_invalid=different,excluded_cells=bad,bytes=scratch.stat().st_size,
                original_hash=hashlib.sha256(src.read_bytes()).hexdigest())
    scratch.replace(dest)
    atomic_text(top,json.dumps(meta,allow_nan=False))
    print('Excluded',different,'bad sample. All other values unchanged',meta['value_range'])
if __name__=='__main__':main(Path(sys.argv[1]))
