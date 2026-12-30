"""Targeted 1 m DTM/surface queries around civilian flying sites.
Only the elevation and measured locations are used when building the models.
"""
import sys,subprocess,concurrent.futures,time
from pathlib import Path
from PIL import Image
layers=[("dtm","digital-terrain-model-dtm","13787b9a-26a4-4775-8523-806d13af58fc__Lidar_Composite_Elevation_DTM_1m"),
        ("first","digital-surface-model-first-return-dsm","df4e3ec3-315e-48aa-aaaf-b5ae74d7b2bb__Lidar_Composite_Elevation_FZ_DSM_1m")]
fields={"Lasham":(-35320,34720,2240,1480),"Parham":(4700,6500,1200,1100),"Ringmer":(45500,5700,1280,910)}
fields.update({"LEC":(-7788,-7540,736,1320),
               "Shoreham":(17416,-3312,1440,1472),
               "Goodwood":(-15480,-1312,1600,1376)})
def get(a):
  site,(x,y,w,h),layer=a
  k,name,code=layer
  folder=Path(sys.argv[1]);folder.mkdir(exist_ok=True,parents=True)
  dst=folder/f'{site}-{k}.tif'
  if dst.exists():return
  x+=502000;y+=108000
  url=(f'https://environment.data.gov.uk/spatialdata/lidar-composite-{name}-1m/wcs?request=GetCoverage&service=WCS&version=2.0.1&coverageId={code}'
       f'&subset=E({x},{x+w})&subset=N({y},{y+h})&format=image%2Ftiff')
  tmp=dst.with_suffix('.part')
  for i in range(3):
    if subprocess.run(['curl','--max-time','100','-sSfL',url,'-o',tmp]).returncode==0:
        try:
          im=Image.open(tmp);im.load();assert im.size==(w,h)
          print(site,k,im.size,im.tag_v2.get(34264,[])[:8],flush=True);tmp.replace(dst);return
        except Exception as e:print(e,flush=True)
    time.sleep(6)
  raise RuntimeError(dst)
if __name__=='__main__':
 with concurrent.futures.ThreadPoolExecutor(2) as pool:list(pool.map(get,[(k,v,j) for k,v in fields.items() for j in layers]))
