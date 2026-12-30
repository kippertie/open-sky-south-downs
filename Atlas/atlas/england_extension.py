"""Rank a further survey pass over unsampled English flight approaches.

The old cache is read-only. A clean APFS clone acquires new data, so any
production render already running always sees its original pair of files.
"""
from .room import census,region
from .terrain import SRC,HOME,full,name,write
import sys,json,os,ctypes,shutil,cv2
import numpy as np,rasterio as rio
from rasterio.features import shapes
from rasterio.transform import Affine
import shapely as sh
sys.path.insert(0,str(HOME/'atlas'))
from ceh import Local
folder=SRC.parent/'extension/ceh'
def clone(a,b):
    if b.exists():
        assert b.stat().st_size>=a.stat().st_size and not b.samefile(a)
        return
    libc=ctypes.CDLL(None,use_errno=True)
    result=libc.clonefile(os.fsencode(a),os.fsencode(b),0)
    if result:raise OSError(ctypes.get_errno(),'clone '+a.name)
    assert b.stat().st_size==a.stat().st_size and not b.samefile(a)
def open_cache():
    folder.mkdir(exist_ok=True,parents=True)
    files=[]
    for k in ('dtm','dsm'):
        for ext in ('.idx','.tif'):
            file=k+ext
            clone(SRC/'ceh'/file,folder/file)
        files.append(Local(folder,k,None))
    return files

def proposals():
    land,missing,a,o,l,t=census()
    england=region('England',land.shape)
    gap=(missing>.03)&england
    # Keep a contiguous apron on each side of a flown route. A single
    # excursion warrants less than repeated low passes or site proximity.
    km=cv2.GaussianBlur((o+1.375*l).astype('f4'),(0,0),2.31)
    freq=np.minimum(1.,np.log1p(km)/np.log(12.))
    local=np.maximum(0.,1.-a['near']/21.)
    sight=cv2.GaussianBlur(.49*a['low']+.34*a['high']+.17*t,(0,0),2.5)
    fly=cv2.GaussianBlur(.36*a['low']+.27*a['high']+.21*freq+.16*local,(0,0),1.46)
    score=.39*sight+.61*fly
    critical=(a['near']<7.5)|(a['edge']<10.)|((l+o)>4.5)
    return gap,score,critical,(np.stack([.36*np.ones_like(l),l,o,t*.36])*missing)*england

def areas(q,critical,gap,limit):
    trans=Affine(600,0,64000,0,600,-4200)
    mask=cv2.morphologyEx((q>=limit).astype('u1'),cv2.MORPH_CLOSE,np.ones((6,6),'u1'))
    mask=cv2.morphologyEx(mask,cv2.MORPH_OPEN,np.ones((4,4),'u1'))
    mask[critical]=1
    use=gap&(mask>0)
    m=cv2.dilate(use.astype('u1'),np.ones((3,3),'u1'))
    blob=cv2.morphologyEx(m,cv2.MORPH_CLOSE,np.ones((4,4),'u1'))
    m|=blob
    out=[]
    for poly,v in shapes(m,mask=m>0,transform=trans):
        p=sh.from_geojson(json.dumps(poly))
        if not p.is_valid:p=p.buffer(0)
        out.append((p,5))
    touched={name(x,y) for x,y in full if m[(y+4200)//600:(y+4200)//600+20,(x-64000)//600:(x-64000)//600+20].any()}
    return out,m>0,touched

def main():
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('--scores',nargs='+',type=float,default=[.35,.32,.3,.28,.265,.25,.21])
    p.add_argument('--save',action='store_true')
    args=p.parse_args()
    if args.save:assert len(args.scores)==1
    gap,score,critical,counts=proposals()
    print('score percentiles',np.percentile(score[gap],[10,20,40,60,80,90]).round(3),flush=True)
    sources=open_cache()
    for limit in args.scores:
        zones,m,tiles=areas(score,critical,gap,limit)
        js=[f.jobs(zones,275000)for f in sources]
        cost=sum(y-x for v in js for *_,x,y in v)
        print('threshold',limit,'expected area, km and woodland',
              [round(float(v[m].sum()))for v in counts],len(tiles),'districts,',
              round(cost/1e9,2),'GB transfer',flush=True)
        if args.save:
            payload=dict(type='FeatureCollection',features=[dict(type='Feature',geometry=sh.geometry.mapping(k),
                         properties=dict(priority=int(v)))for k,v in zones])
            write(folder.parent/'phase5.geojson',json.dumps(payload).encode())
            write(folder.parent/'phase5.list',('\n'.join(sorted(tiles))+'\n').encode())
if __name__=='__main__':main()
