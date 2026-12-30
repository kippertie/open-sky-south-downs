"""Keep crop detail on working fields and return exposed grazing to the hills.

The legacy UK field outlines describe land parcels, not a crop survey.
Measure entire parcels in a consistent national frame. Preserve observed
arable fields and the original field margins. Only change the agricultural
payload of a page. It remains independent of terrain, houses, rights of
way, bridges, trees, drainage, roads and landing strips.
"""
from .revision import NEW,UPDATE,ROOT,overlay
from .terrain import name,areas,original,SRC,OLD,HOME,stamp,write
from .turf.reconcile import extract,encode,view
from . import landuse
from .crops.parcels import classify
from bake.maps import read
from bake.tone import noise
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor,as_completed
from functools import lru_cache
from affine import Affine
from rasterio.features import rasterize
import numpy as np,cv2,shapely as sh
import collections,os,zlib,json,argparse,hashlib,time,sys,struct

BASE=ROOT/'pack'
FORE=UPDATE/'pack/Finished'
STATS=NEW/'metrics/grazing'
N=12000
def path(xy):
    tag=name(*xy)+'.pages'
    edited=BASE/'Finished'/tag
    if edited.is_file():return edited
    return (OLD/'XC' if xy in original else BASE/'Atlas')/tag

def isolate():
    # A private override directory. Do not write through the directory
    # link that earlier builds use to read the original finished plates.
    prior=FORE.with_name('Finished.base')
    if FORE.is_symlink():
        assert FORE.samefile(BASE/'Finished') and not prior.exists()
        reserve=FORE.with_name('Finished.tmp')
        overlay(reserve,BASE/'Finished',{'.pages'})
        FORE.rename(prior);reserve.rename(FORE)
    assert not FORE.is_symlink() and FORE.resolve()==FORE and prior.samefile(BASE/'Finished')
    STATS.mkdir(exist_ok=True)

@lru_cache(16)
def heights(x,y):
    folder=BASE/'Atlas' if (x,y)in areas else OLD/'XC'
    file=folder/(name(x,y)+'.dtm')
    if not file.is_file():return np.zeros((1201,1201),'<i2')
    return np.fromfile(file,'<i2').reshape(1201,1201)

def height_at(x,y):
    # Coordinates in 10 m sample indices. Evaluate neighbouring blocks
    # on their own grid, even when the whole field crosses a block seam.
    a=(x-6400)//1200;b=(y+420)//1200
    # Some uncut coastal polygons extend west of the first tile.
    # Preserve both signed indices when grouping by the owner.
    block=(a.astype("i8")+32768)+65536*b.astype("i8")
    out=np.zeros(x.shape,'f4')
    for value in np.unique(block):
        j,i=divmod(int(value),65536)
        i-=32768
        xx=6400+i*1200; yy=-420+j*1200
        take=block==value
        out[take]=heights(xx*10,yy*10)[y[take]-yy,x[take]-xx]*.1
    return out

def gradients(e,n):
    # Ignore field-edge ditches. Use a 60 m baseline and five samples
    # including an interior marker, with an identical answer on both sides.
    x=np.rint(e*.1).astype('i4');y=np.rint(n*.1).astype('i4')
    z=height_at(x,y)
    g=np.hypot(height_at(x+3,y)-height_at(x-3,y),height_at(x,y+3)-height_at(x,y-3))/60
    return z,g

def decision(polygons,source):
    # Centre and four points half-way towards the sides. When the latter
    # fall outside a concave parcel only actual interior points may vote.
    centre=sh.point_on_surface(polygons)
    x=sh.get_x(centre);y=sh.get_y(centre)
    a,b,c,d=sh.bounds(polygons).T
    e=np.stack([x,.46*a+.54*x,.46*c+.54*x,x,x])
    n=np.stack([y,y,y,.46*b+.54*y,.46*d+.54*y])
    inside=sh.contains_xy(polygons,e,n)
    inside[0]=True
    z,g=gradients(e,n)
    outside=~inside
    z[outside]=np.nan;g[outside]=np.nan
    alt=np.nanmedian(z,axis=0);slope=np.nanmedian(g,axis=0)
    # Model thresholds for ambiguous field outlines, never a claim about
    # the activities or management on any individual parcel.
    north=np.clip((y-490000)/240000,0.,1.)
    high=alt>=370.-north*100.
    steep=(slope>.214)&(alt>155.-north*65.)
    mixed=(slope>.112)&(alt>274.-74.*north)
    mapped=(alt>119.-north*54.)
    if mapped.any():
        # Test at the same representative point for every copy of an
        # outline. Polygons outside this tile's bounds use their owner.
        xx=64000+(x.astype('i4')-64000)//N*N
        yy=-4200+(y.astype('i4')+4200)//N*N
        mask=np.zeros(len(polygons),bool)
        for u,v in set(zip(xx[mapped],yy[mapped])):
            test=mapped&(xx==u)&(yy==v)
            rough=cover_tree(int(u),int(v))
            if rough is not None:
                indices=np.flatnonzero(test)
                ids,_=rough.query(centre[indices],predicate='within')
                mask[indices[ids]]=True
        mapped&=mask
    change=(high|steep|mixed|mapped)&np.isin(source,(33,50))
    ids=np.flatnonzero(change)
    preserved=0
    if len(ids):
        crop,trust=classify(polygons[ids])
        proved=((crop>0)&(crop<=10)|(crop==13))&(trust>=58)
        change[ids[proved]]=False;preserved=int(proved.sum())
    return change,preserved,high,steep,mapped

@lru_cache(12)
def cover_tree(x,y):
    data=landuse.read(x,y,x+N,y+N)
    shapes=[g for key in ('heath','moorland','scrub','wetland','bare_rock','marsh') for g in data.get(key,())]
    return sh.STRtree(shapes) if shapes else None

def plots(x,y):
    layers,_=read(HOME/'layers',x,y)
    items=[]
    # Match original odds of overlapping small parcels winning over a
    # broad land-use footprint. Keep actual meadow, strip and orchard tags.
    for code in (33,50,31,32,34,35,37,40):
        if code not in layers:continue
        polys=layers[code][0];areas=sh.area(polys)
        for i in np.flatnonzero((areas>210)&(areas<8e6)):
            items.append((0 if code==33 and areas[i]>400000 else 1 if code==50 else 2,
                          -areas[i],code,polys[i]))
    if not items:return None
    items.sort(key=lambda q:(q[0],q[1]))
    geoms=np.array([q[3]for q in items]);codes=np.array([q[2]for q in items])
    changes,observed,high,steep,mapped=decision(geoms,codes)
    counts=dict(eligible=int(changes.sum()),observed=observed,high=int((high&changes).sum()),
        steep=int((steep&changes).sum()),mapped=int((mapped&changes).sum()))
    if not changes.any():return counts,None
    mask=rasterize(zip(geoms,changes.astype('u1')),transform=Affine(2,0,x-8,0,2,y-8),
                   out_shape=(6008,6008),dtype='uint8')
    return counts,mask

def soften(tone,select,e,n):
    # Remove the precomputed wheel impressions as well as the sub-metre
    # shader passes. Deterministic variation crosses the eight-metre apron.
    xx=(e-8)//2;yy=(n-8)//2
    # Power-of-two periods give exactly the same subpixel phase on
    # either side of a page boundary. Margin distance stays in its own
    # original plane, where the renderer handles the headland shading.
    coarse=noise(xx,yy,308,308,16)
    small=noise(xx,yy,308,308,4)
    value=128.+7.4*coarse+4.75*small
    tone[select]=(np.clip(np.rint(value[select]*.25),16,48)*4).astype('u1')

def process(job):
    xy,dry,version=job
    x,y=xy
    home=path(xy)
    dst=FORE/home.name
    log=STATS/(home.stem+'.json')
    tag=[version,home.stat().st_size,home.stat().st_mtime_ns]
    if not dry and log.is_file():
        old=json.loads(log.read_bytes())
        if old.get('version')==tag and (not old.get('pages') or (dst.stat().st_size==old['bytes'] and not dst.is_symlink())):return old
    stats=collections.Counter()
    def save():
        item=dict(x=x,y=y,version=tag,**stats)
        if not dry:
            if not item.get('pages'):
                assert not dst.exists() or dst.samefile(home),('stale output',dst)
            write(log,json.dumps(item).encode())
        return item
    # Do not cull by the maximum elevation of the owning block. A small
    # low-lying corner can belong to a field centred in a higher neighbour.
    selection=plots(x,y)
    if selection is None:return save()
    counts,mask=selection
    stats.update(counts)
    if mask is None or not mask.any():return save()
    i,j,addon,pages=extract(home)
    assert (i,j)==(x,y)
    for idx,(packed,length,water,crop)in enumerate(pages):
        if not crop:continue
        a=300*(idx%20);b=300*(idx//20)
        local=mask[b:b+308,a:a+308]
        if not local.any():continue
        buf=bytearray(zlib.decompress(crop))
        assert len(buf)==3*308*308
        cover,rim,tone=view(buf,308,(0,3))
        sel=(local!=0)&(cover>=96)&(cover<160)
        if not sel.any():continue
        stats['cells']+=int(sel[4:-4,4:-4].sum())
        stats['pages']+=1
        if dry:continue
        # Class two is rough pasture in both the landing model and the
        # near renderer. Keep the lower five bits and field margin channel.
        cover[sel]=64+(cover[sel]&31)
        soften(tone,sel,x+2*a,y+2*b)
        pages[idx]=(packed,length,water,zlib.compress(buf,4))
    if stats['pages']and not dry:
        result=encode(x,y,addon,pages)
        assert not FORE.is_symlink() and dst.parent.resolve()==FORE
        write(dst,result)
        stats['bytes']=len(result)
        stats['delta']=len(result)-home.stat().st_size
    return save()

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--jobs',type=int,default=4)
    p.add_argument('--only',nargs='+')
    p.add_argument('--apply',action='store_true')
    args=p.parse_args()
    assert ROOT.name=='Atlas' and (ROOT/'extension/ceh').is_dir()
    if args.apply:isolate()
    group=sorted(areas|original,key=lambda q:(-q[1],q[0]))
    if args.only:group=[tuple(map(int,s.split('_')))for s in args.only]
    assert set(group)<=areas|original
    signature=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()[:16]
    sums=collections.Counter()
    started=time.monotonic()
    stats=[];changed=[];errors=[]
    with ProcessPoolExecutor(args.jobs)as pool:
        tasks=[pool.submit(process,(q,not args.apply,signature))for q in group]
        for j,t in enumerate(as_completed(tasks),1):
            try:result=t.result()
            except Exception as exc:
                errors.append(str(exc));stamp('failure',exc);continue
            stats.append(result)
            if result.get('pages'):changed.append(name(result['x'],result['y']))
            sums.update({key:value for key,value in result.items()if key not in ('x','y','version')})
            if args.only:stamp(result)
            if not j%60 or j==len(group):
                stamp('fields',j,'/',len(group),'districts',len(changed),'pages',sums['pages'],
                      'km2',round(sums['cells']*4.e-6,2),'seconds',round(time.monotonic()-started))
    if errors:raise RuntimeError(errors[:6])
    if args.apply and not args.only:
        write(STATS/'changed.list',('\n'.join(sorted(changed))+'\n').encode())
        write(STATS/'overall.json',json.dumps(dict(signature=signature,checked=len(group),changed=len(changed),counts=sums)).encode())
    stamp(sums)
if __name__=='__main__':main()
