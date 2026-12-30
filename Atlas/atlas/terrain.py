"""Assemble the national 5 m returns cache and derive gap-free 10 m relief.

All processing here is EPSG:27700 and south first. The private .h5m scratch
files contain two 2400² signed int16 arrays at 5 cm, bare earth and above-
ground returns respectively. Missing values are -32768. Each 12 km tile
reads its apron from the actual owners and uses OS Terrain 50 at survey
voids, so a missing LiDAR strip never becomes a cliff at sea level.
"""
import os,sys,time,json,re,functools,collections,hashlib,shutil,argparse
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import numpy as np,rasterio as rio,cv2
from rasterio.windows import Window
from rasterio.enums import Resampling
HOME=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(HOME))
from elevation.heights import check_grid,valid
cv2.setNumThreads(1)
SRC=Path(os.environ.get('XC_CACHE',HOME/'cache'))
OLD=Path(os.environ.get('XC_ORIGINAL',HOME/'original'))
BACK=Path(os.environ.get('XC_PREVIOUS_SURVEYS',SRC.parents[1]))
OUT=Path(os.environ.get('ATLAS_PACK',HOME/'pack'/'Atlas'))
ROOT=SRC/'height'
N=12000;S=2400
NONE=-32768
def pairs(k):return set(map(tuple,json.loads((HOME/k).read_text())))
legacy=pairs('extent.json');areas=pairs('atlas/blocks.json')
original=pairs('region.json');full=legacy|areas
def write(path,b):
    t=path.with_suffix(path.suffix+'.partial');t.write_bytes(b);t.replace(path)
def stamp(*v):print(time.strftime('%H:%M:%S'),*v,flush=True)
def name(x,y):return f'{x}_{y}'
def path(x,y):return ROOT/(name(x,y)+'.h5m')
def panes(x,y,d=1):return [(u,v)for v in range(y-d*N,y+(d+1)*N,N)for u in range(x-d*N,x+(d+1)*N,N)]
def rect(t):return t[0],t[1],t[0]+N,t[1]+N
def intersects(a,b):
    x,y,u,v=a;l,d,r,t=b
    return x<r and y<t and u>l and v>d
def sample_area(d,x,y,w,h,step,method=Resampling.average):
    # Read only the intersecting sample centres. Non-integer windows let
    # the 1, 4 and 5 m grids retain their true pixel registrations.
    l,b,r,t=d.bounds
    i=max(0,int(np.ceil((l-x)/step-.5)));j=max(0,int(np.ceil((b-y)/step-.5)))
    u=min(w,int(np.ceil((r-x)/step-.5)));v=min(h,int(np.ceil((t-y)/step-.5)))
    if u<=i or v<=j:return None
    a=x+i*step;o=y+j*step;z=x+u*step;q=y+v*step
    rx,ry=d.res
    # GDAL clips a window at a raster edge before scaling. Keep the sample
    # centre fixed by using a masked boundless read only at such edges.
    outside=a<l or o<b or z>r or q>t
    slab=Window((a-l)/rx,(t-q)/ry,(z-a)/rx,(q-o)/ry)
    g=d.read(1,window=slab,out_shape=(v-j,u-i),masked=True,out_dtype='float32',resampling=method,boundless=outside)
    arr=g.filled(np.nan)[::-1].copy()
    arr[~valid(arr)]=np.nan
    return np.s_[j:v,i:u],arr
def scot_key(k):
    # Phase names and filenames use different case for the band.
    return k['dataset'],k['native_metre'],re.split(r'_(?:50cm|1m|25cm|2m|dtm|dsm)',Path(k['path']).stem.lower())[0]
def scottish(detailed=True):
    root=SRC/'scotland'
    if not (root/'footprints.json').exists():return []
    # Base terrain uses the original agreed set right across shared
    # borders. Further native pairs refine the 1 m pass and housing only.
    inventory=root/'footprints.json'
    if not detailed and (root/'base-survey.json').exists():inventory=root/'base-survey.json'
    tiles=collections.defaultdict(dict)
    for v in json.loads(inventory.read_bytes()):
        # Some nominal metre rasters have an affine spacing of 1.000003 m.
        # Group them with the matching band at its nominal resolution.
        # Sampling itself always uses the actual file transform.
        if detailed and v['native_metre']==1 and abs(v['metre']-1)<.0001:v['metre']=1.
        p=tiles[scot_key(v)]
        band=v['kind']
        if band in p and p[band]['metre']<=v['metre']:continue
        p[band]=v
    def rank(t):
        r=t['dtm'];z=r['dataset']
        rank={'phase-1':1,'phase-2':2,'outer-hebrides/2019':2.5,
              'phase-3':3,'phase-4':4,'phase-5':5,'hes/luing':5.5,'phase-6':6,
              'orkney-islands-council-23':7,'national-lidar-programme':8,
              'coastal/coastal-2025-2026':9}
        return (-r['metre'],rank.get(z,0),-r['native_metre'],r['path'])
    return sorted([p for p in tiles.values()if 'dtm'in p],key=rank)
def sources(x,y,scots,welsh):
    d=(x,y) in legacy
    src=(BACK/'elevation')if d else (SRC/'elevation')
    g=np.full((S,S),np.nan,np.float32);h=g.copy()
    meta={}
    for j in range(2):
        for i in range(2):
            a=x+6000*i;b=y+6000*j
            sl=np.s_[1200*j:1200*(j+1),1200*i:1200*(i+1)]
            for k,arr in [('dtm',g),('first',h)]:
                p=src/f'{k}-{a}-{b}.tif'
                if not p.exists():continue
                with rio.open(p)as f:
                    check_grid(f,a,b)
                    z=f.read(1,window=Window(16,16,1200,1200),masked=True).filled(np.nan)[::-1]
                    z[~valid(z)]=np.nan
                    if np.any(np.isfinite(z)&(z!=0)):arr[sl]=z
    h-=g
    meta['ea']=int(np.isfinite(g).sum())
    def combine(dtm,top,root,m=5,overwrite=False):
        slab=sample_area(dtm,x,y,S,S,m)
        if slab is None:return
        sl,a=slab;terrain=g[sl];canopy=h[sl]
        ok=np.isfinite(a)
        use=ok if overwrite else ok&~np.isfinite(terrain)
        terrain[use]=a[use]
        canopy[use]=np.nan
        if top:
            for s in range(0,a.shape[0],400):
                # Use independent bounds for each band. Several Scottish
                # acquisitions have different DTM and DSM bounding boxes.
                j=s+sl[0].start;i=sl[1].start
                scan=sample_area(top,x+i*m,y+j*m,a.shape[1],min(400,a.shape[0]-s),m)
                if scan is None:continue
                idx,b=scan;d=canopy[s:][idx];z=a[s:][idx]
                covered=np.isfinite(b)&np.isfinite(z)&(~np.isfinite(d)|use[s:][idx])
                d[covered]=np.maximum(0,b[covered]-z[covered])
        meta[root]=meta.get(root,0)+int(use.sum())
    if welsh:
        with rio.open(SRC/'wales/wales_dtm.tif')as dtm,rio.open(SRC/'wales/wales_dsm.tif')as first:
            combine(dtm,first,'wales')
    for group in scots:
        source=SRC/'scotland'
        with rio.open(source/group['dtm']['path'])as dtm:
            if 'dsm'in group:
                with rio.open(source/group['dsm']['path'])as first:combine(dtm,first,'scotland',overwrite=True)
            else:combine(dtm,None,'scotland',overwrite=True)
    ok=np.isfinite(g)
    if np.any(ok):meta['lo']=float(g[ok].min());meta['hi']=float(g[ok].max())
    meta['surveyed']=int(ok.sum());meta['returns']=int(np.isfinite(h).sum())
    h=np.clip(h,0,72)
    dst=path(x,y)
    q=dst.with_suffix('.partial')
    with open(q,'wb')as stream:
        for b in (g,h):
            np.where(np.isfinite(b),np.rint(b*20),NONE).astype('<i2').tofile(stream)
    assert q.stat().st_size==2*S*S*2
    q.replace(dst)
    write(dst.with_suffix('.json'),json.dumps(meta).encode())
    return meta
def mosaic(x,y,pad=60):
    # A halo for water, tree removal and a doubly shared height edge.
    m=pad//5
    out=np.full((2,S+2*m,S+2*m),NONE,dtype='<i2')
    for a,b in panes(x,y):
        p=path(a,b)
        if not p.exists():continue
        g=np.memmap(p,'<i2',mode='r',shape=(2,S,S))
        i=(a-x)//5+m;j=(b-y)//5+m
        l=max(0,i);t=max(0,j);r=min(S+2*m,i+S);u=min(S+2*m,j+S)
        out[:,t:u,l:r]=g[:,t-j:u-j,l-i:r-i]
    return out
def returns(x,y):
    q=mosaic(x,y)
    dtm=q[0].astype('f4')*.05
    mask=q[0]!=NONE
    dtm[~mask]=np.nan
    first=dtm+q[1].astype('f4')*.05
    first[q[1]==NONE]=np.nan
    return dtm,first,mask
@functools.lru_cache(1)
def terrain50():return np.memmap(OLD/'Britain/Ground.bin','<i2',mode='r',shape=(20000,14000))
@functools.lru_cache(1)
def land20():return np.memmap(OLD/'Britain/Cover.bin','u1',mode='r',shape=(50000,17500))
def cover(x,y,w,h,step):
    i=(x+step//2+np.arange(w)*step)//20;j=(y+step//2+np.arange(h)*step)//20
    a=land20()[np.ix_(j.clip(0,49999),i.clip(0,34999)//2)]
    a=(a>>(4*(i&1)).astype('u1'))&7
    a[:,(i<0)|(i>=35000)]=0;a[(j<0)|(j>=50000)]=0
    return a
def backdrop(x,y,m=0):
    # Map each 10 m node to the same Terrain 50 *cell centres*, including
    # high coasts and the negative sea coordinates in the first grid row.
    i=x//50-5-m//5;j=y//50-5-m//5
    r=252+2*(m//5);ix=i+np.arange(r);iy=j+np.arange(r)
    z=terrain50()[np.ix_(iy.clip(0,19999),ix.clip(0,13999))].astype('f4')*.1
    z[(iy<0)|(iy>=20000)]=0;z[:,(ix<0)|(ix>=14000)]=0
    t=np.arange(-m,1201+m)*10
    a,b=np.meshgrid(((t+x-i*50-25)*.02).astype('f4'),((t+y-j*50-25)*.02).astype('f4'))
    result=cv2.remap(z,a,b,cv2.INTER_CUBIC)
    # Preserve the OS vertical datum. Add only high-frequency relief where
    # Copernicus GLO-30 observes open mountains beyond the lidar surveys.
    root=SRC/'scotland';lst=root/'mountain/footprints.json'
    if y>=525000 and result.max()>350 and lst.is_file():
        padded=20;q=1201+2*m+2*padded
        o=x-(padded+m)*10-5;u=y-(padded+m)*10-5
        got=np.full((q,q),np.nan,'f4')
        for t in json.load(open(lst)):
            if not intersects((o,u,o+q*10,u+q*10),t['bounds']):continue
            with rio.open(root/t['path'])as d:
                r=sample_area(d,o,u,q,q,10,Resampling.cubic)
                if r is not None:
                    sl,a=r;ok=np.isfinite(a);got[sl][ok]=a[ok]
        mask=np.isfinite(got).astype('f4')
        if mask.any():
            def smooth(a):return cv2.GaussianBlur(a,(31,31),4.3)
            z=np.nan_to_num(got);w=smooth(mask)
            residual=z-smooth(z)/np.maximum(.05,w)
            c=np.s_[padded:-padded,padded:-padded]
            fade=np.clip((result-395)/130,0,1)*mask[c]*np.clip((w[c]-.86)*8,0,1)
            result+=np.clip(residual[c],-17,17)*fade*.75
    return result
@functools.lru_cache(1)
def legacyReader():
    from elevation import ground
    far=ground.Far(OLD/'XC/Far.dtm')
    ground.terrain50=lambda:far
    return ground.legacy
def nodes(x,y):
    pad=100;m=pad//10
    a=mosaic(x,y,pad+5)[0]
    ok=a!=NONE
    n=1201+2*m
    def sum4(b):
        return b[::2,::2]+b[1::2,::2]+b[::2,1::2]+b[1::2,1::2]
    k=sum4(ok.astype('f4'));g=sum4(np.where(ok,a,0).astype('f4'))*(.05/np.maximum(k,1))
    assert g.shape==(n,n)
    if k.min()<4:
        base=backdrop(x,y,m)
        # For holes close to surveyed land, carry the local offset to the
        # OS surface for 75 m. Do not drag high cliffs over open water.
        def blur(v):return cv2.GaussianBlur(v,(17,17),3.1)
        support=blur(k)
        delta=np.clip(blur((g-base)*k)/np.maximum(.025,support),-50.,50.)
        co=cover(x-pad-5,y-pad-5,n,n,10)
        fill=base+delta*np.clip(support/.45,0,1)
        fill[(co==0)&(k==0)]=0
        g=np.where(k>0,g,fill)
    g=g[m:-m,m:-m]
    # Legacy XC block heights were quantised from a different survey.
    # Anchor shared edges and taper their difference over 140 m.
    h=np.rint(g*10).astype('<i2')
    # Project each of the surrounding legacy edges onto a 140 m strip.
    # The geometry is computed in common metre coordinates, including the
    # diagonal-only neighbours at convex corners. A full weight pins the
    # old survey exactly. Shared nodes on two new blocks see the same set.
    if set(panes(x,y))&legacy:
        fraction=np.zeros_like(g);total=np.zeros_like(g);peak=np.zeros_like(g)
        for a,b in panes(x,y):
            if (a,b) not in legacy:continue
            p=OLD/'XC'/(name(a,b)+'.dtm')
            z=np.memmap(p,'<i2',mode='r',shape=(1201,1201)) if (a,b) in original else None
            i=(a-x)//10;j=(b-y)//10
            u=np.arange(max(i-14,0),min(i+1215,1201))
            v=np.arange(max(j-14,0),min(j+1215,1201))
            ax=(u-i).clip(0,1200);ay=(v-j).clip(0,1200)
            xx=i+ax;yy=j+ay
            d=np.hypot((xx-u)[None,:],(yy-v)[:,None])
            q=np.maximum(0,1-d/14).astype('f4');q=q*q*(3-2*q)
            sel=np.ix_(v,u)
            distance=q/np.maximum(.000001,1-q)
            if z is None:
                e,n=np.meshgrid(a+10*ax,b+10*ay)
                target=np.rint(legacyReader()(e.ravel(),n.ravel())).reshape(e.shape).astype('f4')
            else:target=z[np.ix_(ay,ax)].astype('f4')
            fraction[sel]+=distance*(target-h[np.ix_(yy,xx)])
            total[sel]+=distance
            peak[sel]=np.maximum(peak[sel],q)
        h+=np.rint(peak*fraction/np.maximum(1.e-7,total)).astype('<i2')
    assert -4400<h.min()<=h.max()<15500
    out=OUT/(name(x,y)+'.dtm')
    write(out,h.tobytes())
    return h
def ready_keys(cache):
    return {(int(p.stem.split('-')[1]),int(p.stem.split('-')[2]))for p in cache.glob('first-*.json')if re.fullmatch(r'first-\d+-\d+',p.stem) and (cache/('dtm-'+p.name[6:])).is_file()}
def schedule(args):
    ROOT.mkdir(exist_ok=True,parents=True);OUT.mkdir(exist_ok=True,parents=True)
    england={tuple(map(int,s.split(',')))for s in args.england.read_text().splitlines()if s}
    done=ready_keys(SRC/'elevation')
    scots=scottish(detailed=False) if args.scotland else []
    welsh=all((SRC/'wales'/f'wales_{k}.tif').is_file()for k in ['dtm','dsm'])
    q=(areas|original)if args.old else areas
    jobs=[]
    for x,y in sorted(q,key=lambda z:(z[1],z[0])):
        if args.only and name(x,y)not in args.only:continue
        if args.northern and y+N<=525000:continue
        if path(x,y).is_file()and not args.force:continue
        if any(k in england and k not in done for k in [(x+i,y+j)for i in [0,6000]for j in [0,6000]]):continue
        wales=intersects(rect((x,y)),(164000,164000,356500,397500))
        if wales and not welsh and not args.partial:continue
        if y+N>525000 and not args.scotland and not args.partial:continue
        items=[p for p in scots if intersects(p['dtm']['bounds'],rect((x,y)))]
        jobs.append((x,y,items,wales and welsh))
    stamp('raw',len(jobs),'available EA',len(done),'of',len(england),'Welsh',welsh,'Scottish',len(scots))
    def capture(job):
        if shutil.disk_usage(ROOT).free<120*10**9:raise IOError('working disk reserve')
        x,y,*_=job
        with rio.Env(GDAL_CACHEMAX=128*1024*1024):rec=sources(*job)
        stamp('h5m',x,y,rec['surveyed'],rec['returns'])
    with ThreadPoolExecutor(args.jobs)as pool:
        list(pool.map(capture,jobs))
    # A separate worker can populate the additional Scottish raw tiles
    # while the southern assembler continues to own all shared node files.
    if args.raw_only:return
    available={t for t in q|original if path(*t).is_file()}
    work=[]
    for x,y in sorted(areas):
        if args.only and name(x,y)not in args.only:continue
        if not args.force and (OUT/(name(x,y)+'.dtm')).exists():continue
        if (x,y) not in available or (not args.partial and (set(panes(x,y))&(areas|original))-available):continue
        work.append((x,y))
    stamp('node targets',len(work))
    def save_node(b):
        z=nodes(*b);stamp('dtm',*b,int(z.min()),int(z.max()))
    with ThreadPoolExecutor(args.jobs)as pool:list(pool.map(save_node,work))
    stamp('ready',len(available),'node grids',len(list(OUT.glob('*.dtm'))))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('england',type=Path)
    p.add_argument('--jobs',type=int,default=3);p.add_argument('--scotland',action='store_true')
    p.add_argument('--old',action='store_true');p.add_argument('--only',nargs='+')
    p.add_argument('--force',action='store_true');p.add_argument('--partial',action='store_true',help='Isolated trial, outputs must be separate')
    p.add_argument('--northern',action='store_true')
    p.add_argument('--raw-only',action='store_true')
    p.add_argument('--minutes',type=int,default=0)
    args=p.parse_args()
    if args.northern and not args.scotland:p.error('Northern panel work requires --scotland')
    if args.partial and OUT==HOME/'pack'/'Atlas':p.error('Use ATLAS_PACK for isolated previews')
    end=time.monotonic()+60*args.minutes
    while True:
        schedule(args)
        if time.monotonic()>=end or len(list(OUT.glob('*.dtm')))==len(areas):break
        time.sleep(150)
