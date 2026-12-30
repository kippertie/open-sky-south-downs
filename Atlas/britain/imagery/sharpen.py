"""Prepare 20 m colour and local structure for the national texture pass."""
import sys,os,math,json,time
from pathlib import Path
import concurrent.futures as cf
import rasterio as rio, numpy as np,cv2
from rasterio.warp import reproject,transform_bounds,Resampling
from affine import Affine
sys.path.insert(0,str(Path(__file__).resolve().parents[2]/'satellite'))
from composite import apply,SUM_LUT
root,original,items=map(Path,sys.argv[1:4])
dest=root/'fine'
dest.mkdir(exist_ok=True)
def find(n,k):
 for d in [root/'ortho',root/'raw',original/'raw']:
    p=d/(n+'-'+k+'.tif')
    if p.is_file() and p.with_suffix('.json').exists():return p
def build(job):
 n,tc,sc=job
 with rio.Env(GDAL_CACHEMAX=32000000),rio.open(tc) as src,rio.open(sc) as label:
    assert src.crs==label.crs and src.width>=5490 and src.bounds==label.bounds
    crs=src.crs
    src_tr=src.transform*Affine.scale(src.width/5490.)
    l,b,r,t=transform_bounds(crs,27700,*src.bounds,densify_pts=65)
    rgb=src.read(out_shape=(3,5490,5490),resampling=Resampling.average).transpose(1,2,0).copy()
    cls=label.read(1)
 valid=np.isin(cls,[2,4,5,6,7])&(rgb.min(2)<149)&(rgb.max(2)>3)&~((cls==7)&(rgb.min(2)>111))
 w=cv2.distanceTransform(valid.astype('u1'),cv2.DIST_L2,3)
 mask=np.clip((w-1)*16,0,255).astype('u1')
 mask=np.minimum(mask,np.minimum(np.arange(5490),5489-np.arange(5490)).clip(0,60).astype('u1')[None,:]*4)
 mask=np.minimum(mask,np.minimum(np.arange(5490),5489-np.arange(5490)).clip(0,60).astype('u1')[:,None]*4)
 i=max(0,math.floor(l/20));j=max(0,math.floor(b/20))
 u=min(35000,math.ceil(r/20));v=min(50000,math.ceil(t/20))
 if i>=u or j>=v:return n
 data=np.empty((4,v-j,u-i),'u1')
 rgba=np.dstack((apply(rgb,SUM_LUT),mask))
 reproject(rgba.transpose(2,0,1),data,src_crs=crs,src_transform=src_tr,
     dst_crs='EPSG:27700',dst_transform=Affine(20,0,i*20,0,20,j*20),dst_nodata=0,resampling=Resampling.bilinear)
 data=data.transpose(1,2,0).copy()
 f=dest/(n+'.png')
 tmp=dest/(n+'.tmp.png')
 assert cv2.imwrite(str(tmp),data,[cv2.IMWRITE_PNG_COMPRESSION,1])
 f.with_suffix('.json').write_text(json.dumps([i,j,u,v]))
 tmp.replace(f)
 print(n,flush=True)
 return n
wanted=set(items.read_text().split())
with cf.ThreadPoolExecutor(2) as ex:
 for lap in range(250):
    queue=[]
    for n in sorted(wanted):
        if (dest/(n+'.png')).exists():continue
        tc=find(n,'TCI');sc=find(n,'SCL')
        if tc and sc:queue.append((n,tc,sc))
    for p in ex.map(build,queue):wanted.discard(p)
    left=[n for n in wanted if not (dest/(n+'.png')).exists()]
    if '--watch' not in sys.argv or not left:break
    time.sleep(4)
print('remaining',len(left),left,flush=True)
