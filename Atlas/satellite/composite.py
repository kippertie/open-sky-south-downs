"""Build seamless 10 m seasonal photo blocks in British National Grid.

The .txt scene file lists Earth Search L2A identifiers, primary dates first.
Dates ordered in SUMMER and SPRING; every supplied asset is a TCI + SCL pair.
An affine interpolation on globally anchored knots and absolute 1/32 pixel
rounding keep shared edges bit-identical across independent worker batches.
Only correct, complete 7-band blocks are published, with a JSON QA record.
"""
from pathlib import Path
from functools import lru_cache
from collections import defaultdict
import argparse, json, sys, time, hashlib, concurrent.futures as cf
import numpy as np
import cv2, rasterio as rio
from pyproj import Transformer
from rasterio.windows import Window
from rasterio.transform import Affine
from PIL import Image, ImageFilter
from seasonal import SIZE,HALO,_grade,_ramp,Seasonal
cv2.setNumThreads(1)
REVISION='2026-12-28.4'
SUMMER=('0729','0719','0731','0801','0811','0823','0816','0814','0831','0805','0825','0626','0624','0617','0906','0918','0904','0712')
SPRING=('0520','0602','0507','0430','0420','0512','0518','0521','0513','0603','0610','0613','0531','0621')
PAD=HALO+500
DIM=(SIZE+2*PAD)//10
CORE=np.s_[50:-50,50:-50]
T=Transformer.from_crs(27700,32630,always_xy=True)
T31=Transformer.from_crs(27700,32631,always_xy=True)
ID=np.repeat(np.arange(256,dtype='u1')[:,None],3,axis=1)
HAZARD=np.zeros(256,dtype='u1');HAZARD[[0,1,3,8,9,10,11]]=1

def stamp(*a):print(time.strftime('%F %T'),*a,flush=True)

def credit(names):
    years=sorted(set(n[10:14] for n in names))
    if not years:raise ValueError('Empty collection')
    text=', '.join(years[:-1])+' and '+years[-1] if len(years)>1 else years[0]
    return 'Contains modified Copernicus Sentinel data '+text+'.'

def lut(levels,curves):
    return np.array([np.interp(range(256),levels,c).round() for c in curves],'u1').T.copy()
# Original Northern.py transfer function from TCI; keep July's field colours.
SUM_LUT=lut([0,30,50,65,80,100,125,160,205,255],[
    [18,54,87,111,132,155,175,196,218,235],[16,44,72,97,122,151,173,194,219,239],
    [17,49,73,90,102,121,145,171,203,226]])
SPR_LUT=lut([0,15,30,50,65,80,100,125,160,205,255],[
    [20,42,63,87,109,128,147,166,187,206,221],[22,48,77,99,116,132,148,166,189,211,229],
    [21,39,57,71,88,101,117,137,162,186,213]])

def apply(a,l):return cv2.LUT(a,l.reshape(256,1,3))

def file(root,name,layer):
    return root/'raw'/f'{name}-{layer}.tif'

@lru_cache(24)
def cloud_interiors(root,name):
    """Find clipped white cloud cores sometimes assigned SCL 5 (bare soil).

    Work in a 40 m full-scene overview so that the connected clouds and
    their margins are identical on either side of a local block edge.
    Preserve isolated reflective surfaces such as white roofs or chalk.
    """
    path=file(root,name,'TCI')
    if not path.exists():path=root/'overview'/path.name
    with rio.open(file(root,name,'SCL')) as d:
        cls=d.read(1,out_shape=(2745,2745))
    clouds=(cls>=8)&(cls<=10)
    if not clouds.any():return None
    with rio.open(path) as d:
        rgb=d.read(out_shape=(3,2745,2745))
    # Coastal shingle, sand and crops can be bright in every season.
    # Reject cold white material, retaining warm reflected ground.
    bright=((cls==5)|(cls==7))&(rgb.min(0)>=140)&(rgb[0].astype('i2')-rgb[2]<=14)
    if not bright.any():return None
    # Reject bright material only when part of a substantial classified
    # cloud. Avoid seeding from isolated misclassified industrial pixels.
    kernel=np.ones((3,3),'u1')
    field=cv2.morphologyEx((bright|clouds).astype('u1'),cv2.MORPH_CLOSE,kernel)
    n,labels,stats,_=cv2.connectedComponentsWithStats(field,connectivity=8)
    seeds=np.bincount(labels[clouds],minlength=n)
    area=stats[:,cv2.CC_STAT_AREA]
    real=((seeds>=24)&(area>=64))|((seeds>=5)&(area>=160))
    real[0]=False
    bad=bright&real[labels]
    if not bad.any():return None
    return cv2.dilate(bad.astype('u1'),kernel,iterations=2)

@lru_cache(64)
def overview(root,name):
    path=file(root,name,'TCI')
    if not path.exists():path=root/'overview'/path.name
    with rio.open(path) as d:
        rgb=d.read(out_shape=(3,687,687)).transpose(1,2,0)
    with rio.open(file(root,name,'SCL')) as d:
        cls=d.read(1,out_shape=(687,687))
    clear=(cv2.dilate(HAZARD[cls],np.ones((3,3),'u1'))==0)&(cls!=6)&(rgb.max(2)>8)
    bad=cloud_interiors(root,name)
    if bad is not None:clear&=cv2.resize(bad,(687,687),interpolation=cv2.INTER_AREA)==0
    return rgb,clear

@lru_cache(256)
def balance(root,name,ref):
    """Only learn a transfer from a shared, clear, co-located land sample."""
    if not ref or name==ref:return ID
    src,sm=overview(root,name);dst,dm=overview(root,ref)
    ok=sm&dm
    if np.sum(ok)<1800:return ID
    levels=[.1,1,8,24,50,72,90,98,99.9]
    q,r=[np.percentile(a[ok],levels,axis=0) for a in (src,dst)]
    corrected=np.empty_like(ID)
    for k in range(3):
        a=np.interp(range(256),[0,*q[:,k],255],[0,*r[:,k],255])
        # Prevent anomalous dark or clipped source tiles shifting the palette.
        corrected[:,k]=np.rint(ID[:,k]+np.clip(a-ID[:,k],-27,27)).astype('u1')
    return corrected

def bounds(name):
    """Sentinel MGRS grids for southern and central England."""
    tile=name.split('_')[1]
    if tile=='31UCS':return 300000,5590200,409800,5700000
    if not tile.startswith('30U'):raise ValueError(tile)
    l={'U':300000,'V':399960,'W':499980,'X':600000,'Y':699960}[tile[3]]
    t={'A':5600040,'B':5700000,'C':5800020,'D':5900040,'E':6000000}[tile[4]]
    return l,t-109800,l+109800,t

def touches(x,y,name):
    l,b,r,t=T.transform_bounds(x-PAD,y-PAD,x+SIZE+PAD,y+SIZE+PAD,densify_pts=4)
    if name[4:6]=='31':
        if r<805700:return False
        l,b,r,t=T31.transform_bounds(x-PAD,y-PAD,x+SIZE+PAD,y+SIZE+PAD,densify_pts=4)
    u,v,w,z=bounds(name)
    return not (w<l-20 or z<b-20 or u>r+20 or v>t+20)

def projection(x,y,project=T):
    # 100 m knots; 10 m BNG cell centres. A fast projection without
    # per-block warp fitting or accumulating rounding across a large grid.
    def axis(a):
        p=a-PAD+5+np.arange(DIM)*10
        q=np.arange(p[0]//100*100,p[-1]+101,100)
        i=(p-q[0])//100
        return q,i,(p-q[i])*.01
    e,i,u=axis(x);n,j,v=axis(y)
    def expand(z):
        a=z[:,i]+u[None,:]*(z[:,i+1]-z[:,i])
        z=a[j]+v[:,None]*(a[j+1]-a[j])
        return np.rint(z*3.2).astype('i4')
    return tuple(expand(a) for a in project.transform(*np.meshgrid(e,n)))

def read(root,name,xy):
    east31=name[4:6]=='31'
    national=isinstance(xy,dict)
    e,n=xy[int(name[4:6])] if national else xy[2:4] if east31 else xy[:2]
    with rio.open(file(root,name,'TCI')) as d:
        expected=xy['bounds'][name[4:9]] if national else bounds(name)
        assert tuple(d.bounds)==tuple(expected) and d.crs.to_epsg()==32600+int(name[4:6])
        # Coordinates first rounded in absolute UTM space; no tile-local drift.
        u=e-int(d.bounds.left*3.2)-16;v=int(d.bounds.top*3.2)-n-16
        l=max(0,int(u.min())//32-2);r=min(d.width,int(u.max())//32+4)
        b=max(0,int(v.min())//32-2);t=min(d.height,int(v.max())//32+4)
        if r<=l or t<=b:return None
        l=l//2*2;b=b//2*2;r=(r+1)//2*2;t=(t+1)//2*2
        rgb=d.read(window=Window(l,b,r-l,t-b)).transpose(1,2,0).copy()
        a=(u-l*32).astype('f4')*(1./32.)
        z=(v-b*32).astype('f4')*(1./32.)
        rgb=cv2.remap(rgb,a,z,cv2.INTER_LINEAR)
    with rio.open(file(root,name,'SCL')) as d:
        cls=d.read(1,window=Window(l//2,b//2,(r-l)//2,(t-b)//2))
        cls=cv2.remap(cls,a*.5-.25,z*.5-.25,cv2.INTER_NEAREST)
    # No-data is separate from clouds: prevent artificial black borders.
    valid=(cls!=0)&(rgb.max(axis=2)>3)
    if east31 and not national:valid&=xy[0]>=805700*3.2
    shadow=(HAZARD[cls]>0)&(cls>0)
    # Ambiguous, spectrally bright cloud fringes are not reliable ground.
    shadow|=(cls==7)&(rgb.min(axis=2)>162)
    if not valid.any():return None
    bad=cloud_interiors(root,name)
    if bad is not None:
        shadow|=cv2.remap(bad,(a+l)*.25-.375,(z+b)*.25-.375,cv2.INTER_NEAREST)>0
    # 360 m feather is inside the filter support. Co-observed adjacent
    # swaths then overlap smoothly, even in multi-date gap fills.
    support=cv2.distanceTransform(valid.astype('u1'),cv2.DIST_L2,5)
    weight=_ramp(support,1.,36.)
    if shadow.any():
        clear=cv2.distanceTransform((~shadow).astype('u1'),cv2.DIST_L2,5)
        weight*=_ramp(clear,6.,16.)
    return rgb,weight,valid&(~shadow)&(support>1)

def season(root,groups,order,xy,refs,allow_fringe=False):
    amount=np.zeros((DIM,DIM),'f4')
    colour=np.zeros((DIM,DIM,3),'f4')
    rescue=np.zeros_like(colour);rescue_mask=np.zeros_like(amount,dtype=bool)
    stats={}
    for date in order:
        if date not in groups or amount.min()>=.999999:continue
        weighted=np.zeros_like(colour);weight=np.zeros_like(amount)
        for name in groups[date]:
            tile=name.split('_')[1]
            obs=read(root,name,xy)
            if obs is None:continue
            rgb,w,clear=obs
            corrected=apply(rgb,balance(root,name,refs.get(tile)))
            weighted+=corrected*w[:,:,None]
            weight+=w
            save=clear&(~rescue_mask)
            rescue[save]=corrected[save]
            rescue_mask|=clear
        take=np.minimum(1.,weight)*(1.-amount)
        colour+=weighted*(take/np.maximum(weight,1.e-7))[:,:,None]
        amount+=take
        stats[date]=round(float(take[CORE].mean()),7)
    # Fill thin swath edges where an observation is valid but weight is
    # small. Never reinstate cloud / cloud shadow pixels.
    if allow_fringe:
        colour+=rescue*((1.-amount)*rescue_mask)[:,:,None]
        amount[rescue_mask]=1.
    colour/=np.maximum(amount,1.e-7)[:,:,None]
    return np.uint8(np.clip(np.rint(colour),0,255)),np.clip(amount,0.,1.),stats

def build(args):
    root,x,y,names,*optional=args
    reserve=optional[0] if optional else []
    rescued={}
    start=time.monotonic()
    groups=defaultdict(list);summer_ref={};spring_ref={}
    for name in names:
        date=name[14:18];tile=name.split('_')[1]
        groups[date].append(name)
        if date=='0729':summer_ref[tile]=name
        if date=='0520':spring_ref[tile]=name
    xy=projection(x,y)
    if any(n[4:6]=='31' for n in names+reserve):xy+=projection(x,y,T31)
    summer,coverage,uses=season(root,groups,SUMMER,xy,summer_ref)
    spring,confidence,suses=season(root,groups,SPRING,xy,spring_ref)
    # Rescue small residuals such as overlapping cloud shadows with
    # the other season at matched radiometry instead of black pixels.
    pinholes=0
    gap=coverage<.999999
    if gap.any():
        rescue,ok,other=season(root,groups,SPRING,xy,summer_ref,True)
        mix=np.minimum(np.float32(1.)-coverage,ok)
        # Use a measured clear summer margin if cloud buffers coincide, but
        # never the underlying contaminated pixels at a real obstruction.
        missing=(coverage+mix)<.0001
        if missing.any():
            edge,valid,_=season(root,groups,SUMMER,xy,summer_ref,True)
            summer[missing]=edge[missing]
            missing &= valid<.0001
        total=np.maximum(coverage+mix,1.e-6)
        mix=(mix/total)[:,:,None]
        summer=np.uint8(np.clip(np.rint(summer*(1.-mix)+rescue*mix),0,255))
        for name in reserve:
            if not missing.any():break
            # Independent observation confined to residual no-data areas.
            # This leaves already accepted overlaps exactly unchanged.
            obs=read(root,name,xy)
            if obs is None:continue
            rgb,w,clear=obs
            available=missing&clear
            if available.any():
                corrected=apply(rgb,balance(root,name,summer_ref.get(name.split('_')[1])))
                summer[available]=corrected[available]
                confidence[available]=0.
                rescued[name]=int(available[CORE].sum())
                missing&=~available
        if missing.any():
            # Rare individual no-data / cloud-classified sensor samples.
            # Interpolate only small pinholes supported within 40 m. All
            # larger defects require independent observations.
            pinholes=int(missing[CORE].sum())
            dist=cv2.distanceTransform(missing.astype('u1'),cv2.DIST_L2,5)
            if dist[CORE].max()>4 or pinholes>500:
                raise ValueError(f'{x} {y} requires another clear scene. Missing {pinholes} pixels')
            good=(~missing).astype('f4')
            def blur(a):return cv2.GaussianBlur(a,(15,15),2.5)
            colour=blur(summer*good[:,:,None])/np.maximum(blur(good),1.e-7)[:,:,None]
            summer[missing]=np.uint8(np.clip(np.rint(colour[missing]),0,255))
            confidence[missing]=0.
        uses['other_season']=round(float(mix[CORE].mean()),7)
        confidence*=1.-mix[:,:,0]
    spring[confidence<1.e-4]=summer[confidence<1.e-4]
    summer=np.asarray(Image.fromarray(apply(summer,SUM_LUT)).filter(ImageFilter.UnsharpMask(radius=1.7,percent=50,threshold=3)))
    spring=_grade(apply(spring,SPR_LUT).astype('f4'))
    light=spring[:,:,0]*.29+spring[:,:,1]*.58+spring[:,:,2]*.13
    spring+=np.clip((light-cv2.GaussianBlur(light,(21,21),2.2))*1.01,-17.,17.)[:,:,None]
    pix=np.dstack([summer[CORE],np.uint8(np.clip(spring[CORE],0,255)),np.uint8(np.rint(confidence[CORE]*255))])
    assert pix.shape==((SIZE+2*HALO)//10,)*2+(7,)
    dest=Seasonal(root).path(x,y)
    record=dict(e=x,n=y,revision=REVISION,rescue=rescued,interpolated=pinholes,source=names,summer=uses,spring=suses,
        mean_spring_confidence=round(float(confidence[CORE].mean()),7),
        summer_rgb=np.round(summer[CORE].mean(axis=(0,1)),2).tolist(),
        sha256=hashlib.sha256(pix.tobytes()).hexdigest())
    jtmp=dest.with_suffix('.part.json')
    prior=dest.exists() and dest.with_suffix('.json').exists()
    if prior and json.loads(dest.with_suffix('.json').read_text())['sha256']==record['sha256']:
        # New observations may be entirely outside the usable footprint,
        # or entirely occluded by a better observation. Avoid invalidating
        # dependent terrain pages if the original raster is byte-identical.
        with rio.open(dest) as d:
            identical=np.array_equal(d.read().transpose(1,2,0)[::-1],pix)
        if identical:
            jtmp.write_text(json.dumps(record)+'\n');jtmp.replace(dest.with_suffix('.json'))
            stamp('unchanged',x,y)
            return
    tmp=dest.with_suffix('.part.tif')
    with rio.open(tmp,'w',driver='GTiff',width=pix.shape[1],height=pix.shape[0],
                  count=7,dtype='uint8',crs='EPSG:27700',compress='deflate',zlevel=2,
                  tiled=True,blockxsize=256,blockysize=256,predictor=2,
                  transform=Affine(10,0,x-HALO,0,-10,y+SIZE+HALO)) as d:
        d.write(pix[::-1].transpose(2,0,1))
        for i,b in enumerate(['summer R','summer G','summer B','spring R','spring G','spring B','spring confidence'],1):
            d.set_band_description(i,b)
        d.update_tags(credit=credit(names+list(rescued)),sources=' '.join(names+list(rescued)))
    with rio.open(tmp) as d:
        assert np.array_equal(d.read().transpose(1,2,0)[::-1],pix)
    if prior:
        from replacements import remember
        remember(dest,record,pix)
    jtmp.write_text(json.dumps(record)+'\n')
    tmp.replace(dest)
    jtmp.replace(dest.with_suffix('.json'))
    stamp('ready',x,y,'summer',uses,'spring',suses,'confidence',record['mean_spring_confidence'],'seconds',round(time.monotonic()-start,2))

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('region',type=Path)
    p.add_argument('scenes',type=Path)
    p.add_argument('--reserve',type=Path,help='Exclusively for residual holes')
    p.add_argument('--jobs',type=int,default=2)
    p.add_argument('--wait',type=int,default=0,help='minutes to wait for incomplete downloads')
    p.add_argument('--rebuild',action='store_true')
    a=p.parse_args()
    (a.root/'blocks').mkdir(exist_ok=True)
    coords=json.loads(a.region.read_text())
    names=[l.split()[0] for l in a.scenes.read_text().splitlines() if l and not l.startswith('#')]
    reserve=a.reserve.read_text().splitlines() if a.reserve else []
    if len(names+reserve)!=len(set(names+reserve)):raise ValueError('Duplicate scene')
    if any(n[14:18] not in SUMMER+SPRING for n in names):raise ValueError('Update season date priority for added scenes')
    tasks={(x,y):[n for n in names if touches(x,y,n)] for x,y in coords}
    for (x,y),scenes in list(tasks.items()):
        path=Seasonal(a.root).path(x,y)
        if path.exists() and not a.rebuild and path.with_suffix('.json').exists():
            current=json.loads(path.with_suffix('.json').read_text())
            if current.get('revision')==REVISION and current['source']==scenes:
                del tasks[(x,y)]
    stamp('scheduled',len(tasks),'of',len(coords),'blocks')
    failed={};deadline=time.monotonic()+60*a.wait
    with cf.ProcessPoolExecutor(a.jobs) as pool:
        while tasks:
            ready={n for n in names+reserve if all(file(a.root,n,k).with_suffix('.json').exists() and file(a.root,n,k).is_file() for k in ('SCL','TCI'))}
            batch=[(x,y) for (x,y),ns in tasks.items() if all(n in ready for n in ns) and all(n in ready or not touches(x,y,n) for n in reserve)]
            if not batch:
                if time.monotonic()>=deadline:break
                time.sleep(10)
                continue
            jobs={pool.submit(build,(a.root,x,y,tasks.pop((x,y)),[n for n in reserve if touches(x,y,n)])):(x,y) for x,y in batch}
            for fut in cf.as_completed(jobs):
                try:fut.result()
                except Exception as e:
                    failed[jobs[fut]]=str(e)
                    stamp('failed',jobs[fut],str(e))
    if tasks:stamp('awaiting assets',len(tasks),'blocks',sorted(set(n for v in tasks.values() for n in v if n not in ready)))
    stamp('complete',len(coords)-len(tasks)-len(failed),'of',len(coords))
    if failed or tasks:sys.exit(1)
if __name__=='__main__':main()
