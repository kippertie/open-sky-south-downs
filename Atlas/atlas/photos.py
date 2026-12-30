"""Assemble two independent 10 m colour seasons from clear Sentinel-2 L2A observations.

The four original MGRS date groups are preferred where available to preserve
the same ground across the edge of the first survey. Further swaths are
registered on the common BNG lattice. Correct cloud fringes before the
radiometric harmonisation, and feather orbital and seasonal joins in place.
"""
import sys,os,json,time,hashlib,collections,argparse,datetime
from pathlib import Path
from functools import lru_cache
from concurrent.futures import ThreadPoolExecutor
import cv2,numpy as np,rasterio as rio
from rasterio.transform import Affine
from pyproj import Transformer
from PIL import Image,ImageFilter
from terrain import HOME,SRC,BACK,OLD,areas,panes,legacy,original,stamp,write,name,cover
sys.path.insert(0,str(HOME/'satellite'))
import composite as c
ROOT=SRC/'satellite';DEST=ROOT/'blocks';D=c.DIM;cut=c.CORE;HALO=c.HALO
GRIDS=json.loads((HOME/'atlas/grids.json').read_text())
projection={k:Transformer.from_crs(27700,32600+k,always_xy=True)for k in [29,30,31]}
rev='29a'
files=[s.split()[0]for s in (HOME/'atlas/photos.txt').read_text().splitlines()if s.startswith('S2')]
def date(n):return n[10:18]
def doy(v):return datetime.datetime.strptime(v,'%Y%m%d').timetuple().tm_yday
def warm(v):return doy(v)>=167
def rank(v):
    fav=['20240729','20240719','20240801','20240811','20250712','20260710'] if warm(v) else ['20240520','20240602','20240507','20240430','20250516','20260525']
    if v in fav:return fav.index(v)
    return 8+.26*abs(doy(v)-(211 if warm(v)else 142))-min(5,.19*sum(1 for n in files if date(n)==v))
order=sorted(set(map(date,files)),key=lambda v:(rank(v),v))
@lru_cache(None)
def tiles(x,y):
    boxes={i:t.transform_bounds(x-c.PAD-55,y-c.PAD-55,x+12000+c.PAD+55,y+12000+c.PAD+55,densify_pts=5)for i,t in projection.items()}
    q=[]
    for k,(a,b,u,v) in GRIDS.items():
        l,d,r,t=boxes[int(k[:2])]
        if a<r and u>l and d<v and t>b:q.append(k)
    return q
@lru_cache(None)
def catalogue(x,y):
    ts=tiles(x,y)
    subset=[n for n in files if n[4:9] in ts]
    return [(dt,[n for n in subset if date(n)==dt])for dt in order if any(date(n)==dt for n in subset)]
class Waiting(Exception):pass
def collect(choices,xy,w,seen,need):
    # Keep the provisional margin separately. It may only be used once
    # all independent clear views have been exhausted, never under a cloud.
    colour=np.zeros((D,D,3),'f4');amount=np.zeros((D,D),'f4')
    edge=np.zeros_like(colour);face=np.zeros_like(amount,dtype=bool)
    best={};details={}
    for dt,jobs in choices:
        if warm(dt)!=w:continue
        if amount.min()>=.999999:break
        g=np.zeros_like(colour);mask=np.zeros_like(amount)
        for k in jobs:
            tif=c.file(ROOT,k,'TCI')
            if not tif.with_suffix('.json').is_file() or not c.file(ROOT,k,'SCL').with_suffix('.json').is_file():
                if need:raise Waiting(k)
                continue
            seen.add(k);t=k[4:9]
            best.setdefault(t,k)
            item=c.read(ROOT,k,xy)
            if item is None:continue
            rgb,weight,clear=item
            grade=c.apply(rgb,c.balance(ROOT,k,best[t]))
            g+=grade*weight[:,:,None]
            mask+=weight
            save=clear&(~face);edge[save]=grade[save]
            face|=clear
        f=np.minimum(1.,mask)*(1.-amount)
        colour+=g*(f/np.maximum(mask,.000001))[:,:,None]
        amount+=f;details[dt]=round(float(f[cut].mean()),6)
    colour/=np.maximum(amount,1.e-7)[:,:,None]
    return colour,np.clip(amount,0,1),edge,face,details
def swaths(x,y,trial):
    q=catalogue(x,y)
    xy={k:c.projection(x,y,projection[k])for k in set(int(n[4:6])for dt,ns in q for n in ns)}
    xy['bounds']=GRIDS
    seen=set()
    rgb,w,fringe,safe,warmth=collect(q,xy,True,seen,not trial)
    cool,v,cm,cs,spring=collect(q,xy,False,seen,not trial)
    # A fully supported clear observation outranks a single dark or hazy
    # fringe from another date. Short residual gaps can borrow the other
    # season, with the difference blended out towards the next clear pixel.
    ww=np.minimum(v,1.-w)
    missing=(w+ww)<.0001
    direct=np.uint8(np.clip(np.rint(rgb),0,255))
    early=np.uint8(np.clip(np.rint(cool),0,255))
    prime=c.apply(direct,c.SUM_LUT)
    other=c.apply(early,c.SUM_LUT)
    borrow=ww/np.maximum(.00001,w+ww)
    late=prime+(other.astype('f4')-prime)*borrow[:,:,None]
    for fringe_data,mask in [(fringe,safe),(cm,cs)]:
        a=missing&mask
        if a.any():
            f=c.apply(fringe_data.astype('u1'),c.SUM_LUT)
            late[a]=f[a]
            missing[a]=False
    miss=int(missing[cut].sum())
    land=0
    # An observation gap can lie entirely outside the saved rectangle
    # but still be inside the colour feather or the sharpening kernel.
    # Include that halo on both sides of every shared strip.
    if missing.any():
        cls=cover(x-c.PAD,y-c.PAD,D,D,10)
        land=int((missing[cut]&(cls[cut]!=0)).sum())
        # Existing 20 m mosaic only where no clear 10 m view is available.
        # The horizon serves as the co-registered 100 m water fallback.
        bkg=coarse(x,y);late[missing]=bkg[missing]
        # The blend of two resolutions is restricted to a 40 m band.
        weight=cv2.GaussianBlur(missing.astype('f4'),(9,9),1.4)
        late+=((bkg-late)*(.64*weight)[:,:,None])
    late=np.asarray(Image.fromarray(np.uint8(np.clip(late+.5,0,255))).filter(ImageFilter.UnsharpMask(radius=1.7,percent=50,threshold=3)))
    early=c._grade(c.apply(early,c.SPR_LUT).astype('f4'))
    light=early[:,:,0]*.29+early[:,:,1]*.58+early[:,:,2]*.13
    early+=np.clip((light-cv2.GaussianBlur(light,(21,21),2.2))*1.01,-17,17)[:,:,None]
    confidence=v*(1.-borrow)
    early[confidence<=.0001]=late[confidence<=.0001]
    pix=np.dstack((late[cut],np.uint8(np.clip(early[cut],0,255)),np.uint8(np.rint(confidence[cut]*255))))
    # Use the old TIFF's unmodified 200 m halo, including the contact
    # pixels. This avoids a second resampling at the historical join.
    tie(x,y,pix)
    rec=dict(revision=rev,x=x,y=y,source=sorted(seen),summer=warmth,spring=spring,other=float(borrow[cut].mean()),
             confidence=round(float(pix[:,:,6].mean()/255),5),fallback=miss,landFallback=land)
    return pix,rec
@lru_cache(1)
def horizon():
    return cv2.imread(str(OLD/'Britain/Far.jpg'))[:,:,::-1].copy()
def coarse(x,y):
    u,v=np.meshgrid((x-c.PAD+5+10*np.arange(D)-64000)*.01-.5,(1015800-y+c.PAD-5-10*np.arange(D))*.01-.5)
    a=cv2.remap(horizon(),u.astype('f4'),v.astype('f4'),cv2.INTER_LINEAR,borderMode=cv2.BORDER_REPLICATE)
    for i,j in panes(x,y):
        if (i,j)not in areas:continue
        p=OLD/'Britain'/(name(i,j)+'.jpg')
        if not p.exists():continue
        g=cv2.imread(str(p))[:,:,::-1].copy()
        q=(i-x+c.PAD)//10;s=(j-y+c.PAD)//10
        l=max(0,q);r=min(q+1200,D);b=max(0,s);t=min(s+1200,D)
        if r<=l or t<=b:continue
        e,n=np.meshgrid((np.arange(l,r,dtype='f4')-q+.5)*.5+1.5,(np.arange(b,t,dtype='f4')-s+.5)*.5+1.5)
        a[b:t,l:r]=cv2.remap(g[::-1],e,n,cv2.INTER_LINEAR)
    return a
def tie(x,y,pix):
    for i,j in panes(x,y):
        if (i,j)not in original:continue
        p=BACK/'satellite'/'blocks'/(name(i,j)+'.tif')
        if not p.is_file():continue
        u=(i-x)//10;v=(j-y)//10
        l=max(0,u);r=min(1240,u+1240);b=max(0,v);t=min(1240,v+1240)
        with rio.open(p)as d:
            a=d.read(window=rio.windows.Window(l-u,1240-(t-v),r-l,t-b)).transpose(1,2,0)[::-1]
        sx=np.minimum(np.arange(l,r)-u+.5,1240+u-np.arange(l,r)-.5)
        sy=np.minimum(np.arange(b,t)-v+.5,1240+v-np.arange(b,t)-.5)
        w=c._ramp(np.minimum(sx[None,:],sy[:,None]).astype('f4'),0.,16.)
        region=pix[b:t,l:r]
        region[:]=np.uint8(np.rint(region+(a.astype('f4')-region)*w[:,:,None]))
def build(x,y,trial=False,dest=DEST):
    t=time.monotonic()
    out=dest/(name(x,y)+'.tif')
    with rio.Env(GDAL_CACHEMAX=200*1024**2):
        pix,rec=swaths(x,y,trial)
        assert pix.shape==(1240,1240,7)and pix[:,:,:3].max()>20
        tmp=out.with_suffix('.new')
        with rio.open(tmp,'w',driver='GTiff',width=1240,height=1240,count=7,dtype='uint8',crs='EPSG:27700',
                      transform=Affine(10,0,x-HALO,0,-10,y+12000+HALO),compress='deflate',zlevel=2,
                      predictor=2,tiled=True,blockxsize=256,blockysize=256)as d:d.write(pix[::-1].transpose(2,0,1))
        rec['sha256']=hashlib.sha256(pix.tobytes()).hexdigest()
        write(out.with_suffix('.json'),json.dumps(rec).encode())
        tmp.replace(out)
    stamp('photo',x,y,'scenes',len(rec['source']),'spring',rec['confidence'],'coarseLand',rec['landFallback'],'seconds',round(time.monotonic()-t,2))
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--jobs',type=int,default=3);p.add_argument('--only',nargs='+');p.add_argument('--force',action='store_true')
    p.add_argument('--trial',type=Path,help='use the available swaths for isolated preview only')
    p.add_argument('--centre',action='store_true',help='additional seasonal references behind the hand-detailed core')
    p.add_argument('--minutes',type=int,default=0)
    a=p.parse_args();dest=DEST if not a.trial else a.trial/'blocks'
    dest.mkdir(exist_ok=True,parents=True)
    region=sorted((legacy-original)if a.centre else areas,key=lambda z:(z[1],z[0]))
    if a.only:region=[t for t in region if name(*t)in a.only]
    limit=time.monotonic()+60*a.minutes
    waiting={};failed=set();skip=set();seen=set()
    while True:
        ready={p.name.split('-')[0]for p in (ROOT/'raw').glob('*-TCI.json')} & {p.name.split('-')[0]for p in (ROOT/'raw').glob('*-SCL.json')}
        batch=[]
        for t in region:
            if t in skip or t in failed:continue
            key=name(*t)
            if not a.force and (dest/(key+'.tif')).is_file()and (dest/(key+'.json')).is_file():
                skip.add(t);continue
            if t in waiting and waiting[t]not in ready:continue
            if not a.trial:
                q=catalogue(*t)
                # Do not attempt a swath until the leading colour date for
                # each season has been downloaded.
                late=next((v for dt,v in q if warm(dt)),[])
                early=next((v for dt,v in q if not warm(dt)),[])
                if not set(late+early)<=ready:continue
            batch.append(t)
        stamp('candidate tiles',len(batch),'made',len(skip),'errors',len(failed),'available',len(ready))
        def task(t):
            try:
                build(*t,bool(a.trial),dest);skip.add(t)
            except Waiting as exc:waiting[t]=exc.args[0]
            except Exception:
                import traceback
                traceback.print_exc();failed.add(t)
        with ThreadPoolExecutor(a.jobs)as pool:list(pool.map(task,batch))
        if len(skip)+len(failed)==len(region) or time.monotonic()>=limit:break
        time.sleep(75)
    stamp('finished',len(skip),'of',len(region),'error',sorted(failed))
    if failed:raise RuntimeError(failed)
if __name__=='__main__':main()
