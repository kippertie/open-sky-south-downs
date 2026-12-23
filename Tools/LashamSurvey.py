"""Collect licensed EA DTM and DSM/first data in the British National Grid.
Standalone acquisition only. Skips tiles already validated in the requested folder.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
import sys,subprocess,time,os
src=Path(sys.argv[1]);src.mkdir(exist_ok=True,parents=True)
layers=[("dtm","digital-terrain-model-dtm","13787b9a-26a4-4775-8523-806d13af58fc__Lidar_Composite_Elevation_DTM_1m"),
        ("first","digital-surface-model-first-return-dsm","df4e3ec3-315e-48aa-aaaf-b5ae74d7b2bb__Lidar_Composite_Elevation_FZ_DSM_1m")]
def get(task):
 x,y,kind=task
 k,name,code=layers[kind]
 path=src/f'{k}-{x}-{y}.tif'
 if path.is_file():return
 url=(f'https://environment.data.gov.uk/spatialdata/lidar-composite-{name}-1m/wcs?request=GetCoverage&service=WCS&version=2.0.1&coverageId={code}'
      f'&subset=E({x},{x+7200})&subset=N({y},{y+5100})&scaleFactor=0.2&format=image%2Ftiff')
 tmp=path.with_suffix('.part')
 for attempt in range(2):
    start=time.time()
    ok=subprocess.run(['curl','-fsSL','--max-time','170',url,'-o',tmp]).returncode==0
    if ok:
        try:
            with Image.open(tmp) as im:
                assert im.mode=='F' and im.size==(1440,1020),(im.mode,im.size)
                if 34264 in im.tag_v2:assert all(abs(a-b)<1.e-6 for a,b in zip(im.tag_v2[34264][:8],(5,0,0,x,0,-5,0,y+5100))),im.tag_v2[34264]
                im.load()
            os.replace(tmp,path);print(path.name,round(time.time()-start),flush=True);time.sleep(2);return
        except Exception as e:print(e,flush=True)
    time.sleep(10+attempt*10)
 print('Unavailable',path,flush=True)
tasks=[(460000+7200*i,132000+5100*j,k) for k in range(2) for i,j in [(1,2),(0,2)]+[(i,j) for j in range(4) for i in range(4) if j!=2 or i>1]]
with ThreadPoolExecutor(2) as pool:list(pool.map(get,tasks))

