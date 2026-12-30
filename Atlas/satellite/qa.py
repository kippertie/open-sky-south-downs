"""Validate TIFF grids, seam identity, checksums, and preview the regional mosaic."""
from pathlib import Path
import argparse,json,hashlib
import numpy as np
import cv2,rasterio as rio
from PIL import Image
from seasonal import SIZE,HALO,Seasonal
def key(a):return hashlib.sha256(a.tobytes()).hexdigest()
def check(path,cache,x,y):
    meta=json.loads(path.with_suffix('.json').read_text())
    cachefile=cache/(path.stem+'.npz')
    if cachefile.exists():
        with np.load(cachefile) as z:
            if str(z['digest'])==meta['sha256']:return {k:z[k] for k in z.files}
    with rio.open(path) as d:
        dim=(SIZE+2*HALO)//10
        if (d.crs.to_epsg()!=27700 or d.width!=dim or d.height!=dim or d.count!=7 or
            set(d.dtypes)!={'uint8'} or d.res!=(10.,10.) or
            tuple(d.bounds)!=(x-HALO,y-HALO,x+SIZE+HALO,y+SIZE+HALO)):
            raise ValueError(f'Bad grid {path}')
        pix=d.read().transpose(1,2,0)[::-1]
    digest=key(pix)
    if digest!=meta['sha256']:raise ValueError(f'check failed {path}')
    halo=HALO//10;ov=halo*2
    body=pix[halo:-halo,halo:-halo]
    layers=[cv2.resize(body[:,:,i:i+3].copy(),(100,100),interpolation=cv2.INTER_AREA) for i in (0,3)]
    out=dict(digest=digest,west=key(pix[:,:ov]),east=key(pix[:,-ov:]),south=key(pix[:ov]),north=key(pix[-ov:]),
        summer=layers[0],spring=layers[1],confidence=cv2.resize(body[:,:,6],(100,100),interpolation=cv2.INTER_AREA),
        alternate=meta['summer'].get('other_season',0),support=meta['mean_spring_confidence'])
    np.savez_compressed(cachefile,**out)
    return out

def main(root,region,cache):
    cache.mkdir(parents=True,exist_ok=True)
    s=Seasonal(root)
    coords=json.loads(region.read_text());data={}
    if len(set(map(tuple,coords)))!=len(coords):raise ValueError('Duplicate block')
    e,n=np.min(coords,axis=0);r,t=np.max(coords,axis=0)+SIZE
    size=(int((t-n)//120),int((r-e)//120))
    frames={k:np.full(size+ext,32,'u1') for k,ext in [('summer',(3,)),('spring',(3,)),('confidence',())]}
    for x,y in coords:
        path=s.path(x,y)
        if not path.exists():continue
        row=data[x,y]=check(path,cache,x,y)
        i,j=(x-e)//120,(t-y-SIZE)//120
        for k,image in frames.items():image[j:j+100,i:i+100]=row[k][::-1]
    pairs=0;problems=[]
    for (x,y),row in data.items():
        for d,a,b in [((x+SIZE,y),'east','west'),((x,y+SIZE),'north','south')]:
            if d not in data:continue
            pairs+=1
            if str(row[a])!=str(data[d][b]):problems.append((x,y,a))
    stats=dict(total=len(coords),ready=len(data),pairs=pairs,nonidentical=problems,
        mean_other_season=float(np.mean([v['alternate'] for v in data.values()])),
        mean_spring_confidence=float(np.mean([v['support'] for v in data.values()])))
    print(json.dumps(stats))
    (cache/'report.json').write_text(json.dumps(stats,indent=2)+'\n')
    for k,a in frames.items():
        Image.fromarray(a).save(cache/(k+'.jpg'),quality=93)
        Image.fromarray(cv2.resize(a,None,fx=.36,fy=.36,interpolation=cv2.INTER_AREA)).save(cache/(k+'-small.jpg'),quality=92)
    if problems or len(data)!=len(coords):raise ValueError('Incomplete coverage or non-identical overlap, see report.json')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path);p.add_argument('region',type=Path);p.add_argument('cache',type=Path)
    a=p.parse_args()
    main(a.root,a.region,a.cache)
