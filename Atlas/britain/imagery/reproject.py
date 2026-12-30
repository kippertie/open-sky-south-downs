"""Prepare reproducible clear Sentinel-2 overviews for the British grid.
Only the selected static optical products are read, no queries at runtime.
"""
import os,sys,math,json,time,concurrent.futures as cf
from pathlib import Path
import numpy as np,rasterio as rio,cv2
from rasterio.warp import reproject,transform_bounds,Resampling
from affine import Affine
cv2.setNumThreads(1)
root,original,catalogue=map(Path,sys.argv[1:4])
out=root/'bng';out.mkdir(exist_ok=True)
watch='--watch' in sys.argv
def find(name,layer):
 for d in [root,original]:
  for sub in ['raw','overview']:
   p=d/sub/f'{name}-{layer}.tif'
   if p.is_file() and p.with_suffix('.json').exists():return p
def build(item):
 name,tci,scl=item
 with rio.Env(GDAL_CACHEMAX=32000000),rio.open(tci) as src,rio.open(scl) as cl:
    crs=src.crs
    assert crs==cl.crs and src.bounds==cl.bounds
    rgb=src.read(out_shape=(3,2745,2745),resampling=Resampling.average).transpose(1,2,0).copy()
    label=cl.read(1,out_shape=(2745,2745),resampling=Resampling.nearest)
    src_tr=src.transform*Affine.scale(src.width/2745.)
    bounds=transform_bounds(crs,27700,*src.bounds,densify_pts=65)
 # Valid veg, bare, shaded and water. Enlarge cloud, ice and shadow veto.
 safe=np.isin(label,[2,4,5,6,7])&(rgb.max(2)>3)
 safe&=~((rgb.min(2)>150)&(rgb.max(2)>175))
 safe&=~((label==7)&(rgb.min(2)>119))
 stamp=cv2.distanceTransform(safe.astype('u1'),cv2.DIST_L2,3)
 mask=np.where(safe,4+np.minimum(1,np.maximum(0,(stamp-1)/7))*251,0).astype('u1')
 # Independent geotransforms, preserving area and false easting at UTM zone seams.
 l,b,r,t=bounds
 i0=max(0,math.floor(l/40));j0=max(0,math.floor(b/40))
 i1=min(17500,math.ceil(r/40));j1=min(25000,math.ceil(t/40))
 if i0>=i1 or j0>=j1:return name
 data=np.empty((4,j1-j0,i1-i0),'u1')
 rgba=np.dstack((rgb,mask))
 reproject(rgba.transpose(2,0,1),data,src_crs=crs,src_transform=src_tr,
    dst_crs='EPSG:27700',dst_transform=Affine(40,0,i0*40,0,40,j0*40),dst_nodata=0,resampling=Resampling.bilinear)
 target=out/(name+'.png')
 tmp=out/(name+'.tmp.png')
 assert cv2.imwrite(str(tmp),data.transpose(1,2,0),[cv2.IMWRITE_PNG_COMPRESSION,1])
 target.with_suffix('.json').write_text(json.dumps([i0,j0,i1,j1]));tmp.replace(target)
 print('projected',name,int(np.sum(data[3]>100)),flush=True)
 return name
wanted=set(catalogue.read_text().split())
with cf.ThreadPoolExecutor(3) as ex:
 for lap in range(250):
    queue=[]
    for name in sorted(wanted):
        if (out/(name+'.png')).exists():continue
        tc=find(name,'TCI');sc=find(name,'SCL')
        if tc and sc:queue.append((name,tc,sc))
    for p in ex.map(build,queue):wanted.discard(p)
    left=[n for n in wanted if not (out/(n+'.png')).exists()]
    if not watch or not left or (root/'end').exists():break
    time.sleep(4)
print('remaining',len(left),left,flush=True)
