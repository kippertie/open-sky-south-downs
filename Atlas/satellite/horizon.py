"""40 m terrain look-ahead and salt water with co-registered OS elevation.

Run after building Far.dtm and the local survey blocks, with the definitive
scene list. All coordinates are derived from Far.dtm. A staged version can
be inspected with --preview. Final delivery always checks coverage.
Contains modified Copernicus Sentinel data 2023, 2024 and 2025.
Contains OS data © Crown copyright and database right 2026.
For uniform tone, the summer detail inside the active scenery is composited
either entirely from the baked textures, or entirely from the survey.
Preserve all app credits for derived imagery.
"""
from pathlib import Path
import argparse, json, struct
import rasterio as rio
from rasterio.transform import Affine
from rasterio.warp import transform_bounds,reproject,Resampling
from pyproj import Transformer
from PIL import Image
import numpy as np
import cv2
from composite import stamp,apply,SUM_LUT,balance,file as original_file,HAZARD,SUMMER,SPRING,credit,cloud_interiors
from seasonal import Seasonal,_ramp,SIZE
cv2.setNumThreads(1)
STEP=40
SURVEY_CREDIT='Contains OS data Crown copyright 2026.'
BAKE_CREDIT='OSM contributors ODbL 1.0. UKFields Bancroft and Wilkins.'

def file(root,name,layer):
    path=original_file(root,name,layer)
    return path if path.exists() else root/'overview'/path.name

class Domain:
    def __init__(self,far):
        with far.open('rb') as f:magic,self.west,self.south,res,w,h=struct.unpack('<8s5i',f.read(28))
        if magic!=b'OSXCFAR1' or res!=50 or far.stat().st_size!=28+2*w*h:raise ValueError('Invalid terrain grid')
        self.east=self.west+(w-1)*50;self.north=self.south+(h-1)*50
        self.w=(self.east-self.west)//STEP;self.h=(self.north-self.south)//STEP
        if (self.east-self.west)%STEP or (self.north-self.south)%STEP or self.w%2 or self.h%2 or max(self.w,self.h)>16384:
            raise ValueError('Unexpected texture dimensions')
        self.tr=Affine(STEP,0,self.west,0,-STEP,self.north)
        self.ground=np.memmap(far,'<i2','r',offset=28,shape=(h,w))
        self.bounds=(self.west,self.south,self.east,self.north)
        self.shape=(self.h,self.w)

    def window(self,src):
        l,b,r,t=transform_bounds(src.crs,27700,*src.bounds,densify_pts=53)
        x=max(0,int((l-self.west)//STEP)-3);y=max(0,int((self.north-t)//STEP)-3)
        w=min(self.w,int((r-self.west)//STEP)+4)-x
        h=min(self.h,int((self.north-b)//STEP)+4)-y
        if w<=0 or h<=0:return None
        return np.s_[y:y+h,x:x+w],(h,w),self.tr*Affine.translation(x,y)

    def sea_level(self):
        # Far grid nodes are 50 m apart and south first; image cells are
        # sampled on their 40 m centres, north first. Interpolate in dm.
        low=np.zeros(self.shape,bool)
        x=(np.arange(self.w,dtype='f4')+.5)*.8
        for j in range(0,self.h,512):
            y=(self.h-(np.arange(j,min(self.h,j+512),dtype='f4')+.5))*.8
            alt=cv2.remap(self.ground,*np.meshgrid(x,y),cv2.INTER_LINEAR,borderMode=cv2.BORDER_REPLICATE)
            low[j:j+len(y)]=alt<=26
        return low

    def export(self,path,data,attribution):
        tmp=path.with_suffix('.part.tif')
        shape=data.shape
        assert shape[:2]==self.shape
        with rio.open(tmp,'w',driver='GTiff',width=self.w,height=self.h,count=1 if data.ndim==2 else shape[2],
            dtype='uint8',crs='EPSG:27700',compress='deflate',zlevel=2,predictor=2,
            tiled=True,blockxsize=256,blockysize=256,transform=self.tr) as d:
            d.write(data[None] if data.ndim==2 else data.transpose(2,0,1))
            d.update_tags(credit=attribution)
        tmp.replace(path)

def project(domain,path,layer,rejected=None):
    with rio.open(path) as d:
        window=domain.window(d)
        if not window:return None
        sl,shape,tr=window
        # Use the cloud-optimised overview for a bounded 40m working set.
        band=d.read(out_shape=(d.count,2745,2745),resampling=Resampling.nearest if layer=='SCL' else Resampling.average)
        if rejected is not None:band[0,rejected>0]=9
        a=np.zeros((d.count,*shape),'u1')
        reproject(band,a,src_crs=d.crs,src_transform=d.transform*Affine.scale(d.width/2745.,d.height/2745.),
                  dst_crs='EPSG:27700',dst_transform=tr,src_nodata=0,dst_nodata=0,
                  resampling=Resampling.nearest if layer=='SCL' else Resampling.bilinear,num_threads=1)
    return sl,a[0] if layer=='SCL' else a.transpose(1,2,0).copy()

def priority(name):
    date=name[14:18]
    dates=list(dict.fromkeys((*SUMMER,'0829','0809','0824','0914',*SPRING)))
    # Autumn 2023 and the spring surveys are last-resort fills.
    pos=dates.index(date) if date in dates else len(dates)
    return pos+(30 if name[10:14]=='2023' else 0),name

def mosaic(dom,root,names):
    refs={}
    photo=np.zeros((*dom.shape,3),'u1')
    reliable=np.zeros(dom.shape,'u1')
    count=np.zeros(dom.shape,'u1')
    wet=np.zeros(dom.shape,'u1')
    for name in sorted(names,key=priority):
        refs.setdefault(name[4:9],name)
    for name in sorted(names,key=priority,reverse=True):
        mask=project(dom,file(root,name,'SCL'),'SCL',cloud_interiors(root,name))
        if not mask:continue
        sl,cls=mask
        _,rgb=project(dom,file(root,name,'TCI'),'TCI')
        # Use independent clear-pixel votes to reject transient cloud shadows.
        valid=(HAZARD[cls]==0)&(rgb.max(axis=2)>0)
        valid&=~((cls==7)&(rgb.min(axis=2)>162))
        count[sl]+=valid
        wet[sl]+=valid&(cls==6)
        if not valid.any():continue
        lut=balance(root,name,refs[name[4:9]])
        rgb=apply(rgb,lut)
        weight=_ramp(cv2.distanceTransform(valid.astype('u1'),cv2.DIST_L2,5),1.,6.)
        q=reliable[sl];p=photo[sl]
        # Never allow a low-confidence edge sample to hide a solid interior.
        # If there is no better observation keep the measured swath margin.
        w=np.where((q==0)&valid,1.,weight)
        p[:]=np.uint8(np.clip(np.rint(p.astype('f4')+(rgb.astype('f4')-p)*w[:,:,None]),0,255))
        np.maximum(q,np.where(valid,1+np.rint(254*weight),0).astype('u1'),out=q)
        stamp('projected',name,int(valid.sum()))
    # Match the same transfer function as the corridor; let distance and
    # screen filtering hide sub-pixel detail. Fill gaps only after adding
    # any available higher-resolution, directly registered survey plates.
    return apply(photo,SUM_LUT),reliable,count,wet

def tiles(dom,root,pack,region,photo,q,source='auto',preview=False):
    def available(x,y):
        image=pack/f'{x}_{y}.jpg'
        study=Seasonal(root).path(x,y)
        return image.exists() and (not study.exists() or image.stat().st_mtime_ns>=study.stat().st_mtime_ns)
    if source=='auto':source='baked' if all(available(x,y) for x,y in region) else 'survey'
    if source=='baked' and not all(available(x,y) for x,y in region):
        raise ValueError('Some local summer textures missing or older than source imagery')
    n_baked=0;n_mosaic=0
    overlay=np.zeros_like(photo);mask=np.zeros(dom.shape,'u1')
    for x,y in region:
        src=pack/f'{x}_{y}.jpg'
        if source=='baked':
            with Image.open(src) as d:
                if d.size!=(1208,1208):raise ValueError(src)
                rgb=np.asarray(d.convert('RGB'))[4:-4,4:-4]
            n_baked+=1
        elif Seasonal(root).path(x,y).exists():
            rgb=Seasonal(root).read(x,y,SIZE,SIZE)[0][::-1]
            n_mosaic+=1
        elif preview:continue
        else:raise FileNotFoundError(Seasonal(root).path(x,y))
        i=(x-dom.west)//STEP;j=(dom.north-y-SIZE)//STEP
        assert (i*STEP+dom.west,j*STEP+y+SIZE)==(x,dom.north)
        dim=SIZE//STEP
        overlay[j:j+dim,i:i+dim]=cv2.resize(rgb,(dim,dim),interpolation=cv2.INTER_AREA)
        mask[j:j+dim,i:i+dim]=1
    # Fade only at outer edges, never between adjacent plates.
    support=cv2.distanceTransform(mask,cv2.DIST_L2,3)
    for j in range(0,dom.h,256):
        sl=np.s_[j:j+256]
        w=np.where(q[sl]==0,mask[sl],_ramp(support[sl],0.,25.))
        photo[sl]=np.uint8(np.rint(photo[sl]*(1.-w[:,:,None])+overlay[sl]*w[:,:,None]))
        q[sl][mask[sl]>0]=255
    return n_baked,n_mosaic

def channel(dom,count,wet):
    sea=((wet>0)&(wet*2>=count)).astype('u1')
    del count,wet
    sea=cv2.morphologyEx(sea,cv2.MORPH_CLOSE,np.ones((5,5),'u1'))
    sea&=dom.sea_level().astype('u1')
    # Only large water bodies extending to an outside edge are salt water.
    # This omits inland reservoirs and preserves islands and estuaries.
    n,ids,stats,_=cv2.connectedComponentsWithStats(sea,connectivity=8)
    outer=np.unique(np.concatenate([ids[0],ids[-1],ids[:,0],ids[:,-1]]))
    keep=np.zeros(n,'u1')
    keep[outer]=stats[outer,cv2.CC_STAT_AREA]>1800
    keep[0]=0;sea=keep[ids];del ids
    dist=cv2.distanceTransform(sea,cv2.DIST_L2,5)
    np.minimum(dist,16.4,out=dist)
    support=cv2.GaussianBlur(dist,(5,5),.95)
    return cv2.convertScaleAbs(support,alpha=255./16.4)

def offshore(photo,water):
    """Feather changes in tide and sun glint between offshore swaths.

    Sample only saltwater to avoid colour bleed past a beach, sandbank or
    island. Shore pixels keep their original colour and land is untouched.
    The renderer adds the near-field reflections and waves.
    """
    h,w=water.shape
    low=(w//8,h//8)
    ocean=cv2.resize(water,low,interpolation=cv2.INTER_AREA).astype('f4')/255.
    colour=cv2.resize(photo,low,interpolation=cv2.INTER_AREA).astype('f4')
    support=_ramp(ocean,.35,.96)*(1.-.99*_ramp(colour.min(2),112,167))
    def feather(scale):
        def smooth(p):return cv2.GaussianBlur(p,(0,0),scale)
        amount=smooth(support)
        rgb=smooth(colour*support[:,:,None])/np.maximum(amount[:,:,None],1.e-5)
        return rgb,amount
    local,near=feather(4.8)
    broad,far=feather(15.)
    u=.77*_ramp(near,.02,.20)
    sea=local*u[:,:,None]+broad*(1.-u[:,:,None])
    remote=cv2.resize(np.uint8(np.rint(np.clip(sea,0.,255.))),(w,h),interpolation=cv2.INTER_LINEAR)
    valid=cv2.resize(np.uint8(255.*_ramp(far,.004,.035)),(w,h),interpolation=cv2.INTER_LINEAR)
    for j in range(0,h,256):
        sl=np.s_[j:j+256]
        weight=(_ramp(water[sl].astype('f4'),42.,246.)*valid[sl]*(1./255.))[:,:,None]
        photo[sl]=np.uint8(np.rint(photo[sl]*(1.-weight)+remote[sl]*weight))

def persistent_surfaces(dom,root,names,photo,missing):
    """Recover small, persistent classification conflicts by repeat views.

    A cliff shadow or quarry may be classified as cloud or shadow on every
    pass. Require agreement from at least three separate acquisition dates
    across at least three weeks before using any one of those measurements.
    Never apply this test to large areas of missing imagery.
    """
    from datetime import date
    rows,cols=np.nonzero(missing)
    if not len(rows) or len(rows)>10000:return 0
    e=dom.west+(cols+.5)*STEP
    n=dom.north-(rows+.5)*STEP
    points={}
    for epsg in (32630,32631):
        points[epsg]=Transformer.from_crs(27700,epsg,always_xy=True).transform(e,n)
    observations=[{} for _ in rows]
    for name in sorted(names,key=priority):
        with rio.open(file(root,name,'TCI')) as src:
            x,y=points[src.crs.to_epsg()]
            u=np.floor((x-src.bounds.left)/STEP).astype('i4')
            v=np.floor((src.bounds.top-y)/STEP).astype('i4')
            idx=np.flatnonzero((u>=0)&(v>=0)&(u<2745)&(v<2745))
            if not len(idx):continue
            pixels=src.read(out_shape=(3,2745,2745))[:,v[idx],u[idx]].T
        with rio.open(file(root,name,'SCL')) as src:
            classification=src.read(1,out_shape=(2745,2745))[v[idx],u[idx]]
        day=date.fromisoformat(name[10:18]).toordinal()
        for i,rgb,cls in zip(idx,pixels,classification):
            if cls in (0,1) or rgb.max()<8:continue
            observations[i].setdefault(day,rgb)
    found=0
    for r,c,obs in zip(rows,cols,observations):
        if len(obs)<3:continue
        values=np.asarray(list(obs.values()),'i2')
        dates=np.asarray(list(obs))
        median=np.median(values,axis=0)
        error=np.max(np.abs(values-median),axis=1)
        good=error<=18
        if good.sum()<max(3,len(obs)*.6) or np.ptp(dates[good])<21:continue
        actual=values[error.argmin()]
        photo[r,c]=SUM_LUT[actual,np.arange(3)]
        missing[r,c]=0
        found+=1
    return found

def deliver(pixels,path,**opts):
    tmp=path.with_suffix('.part'+path.suffix)
    Image.fromarray(pixels).save(tmp,**opts)
    with Image.open(tmp) as d:
        d.load()
        if d.size!=(pixels.shape[1],pixels.shape[0]):raise ValueError(path)
    tmp.replace(path)

def main(args):
    dom=Domain(args.pack/'Far.dtm')
    # The known, locally generated far texture exceeds Pillow's default
    # advisory size, but is bounded above by the target GPU limit.
    Image.MAX_IMAGE_PIXELS=max(Image.MAX_IMAGE_PIXELS,dom.w*dom.h)
    stamp('grid',dom.bounds,dom.shape)
    names=[n.strip() for n in args.scenes.read_text().splitlines() if n.strip() and not n.startswith('#')]
    if args.preview:
        names=[n for n in names if all(file(args.root,n,l).exists() for l in ('TCI','SCL'))]
    if len(names)!=len(set(names)):raise ValueError('Duplicate scene')
    photo,q,count,wet=mosaic(dom,args.root,names)
    baked,survey=tiles(dom,args.root,args.pack,json.loads(args.region.read_text()),photo,q,args.local,args.preview)
    missing=(q==0).astype('u1');holes=int(missing.sum())
    radius=float(cv2.distanceTransform(missing,cv2.DIST_L2,5).max())*STEP
    stamp('coverage',len(names),'scenes',baked,'finished',survey,'unpainted',holes,'missing',round(radius),'m radius')
    recovered=0
    if holes and radius<=200 and holes<=10000:
        recovered=persistent_surfaces(dom,args.root,names,photo,missing)
        holes-=recovered
        radius=float(cv2.distanceTransform(missing,cv2.DIST_L2,5).max())*STEP if holes else 0.
        stamp('stable repeat observations',recovered,'interpolating',holes,'remaining')
    if holes:
        deliver(missing*255,args.root/'HorizonVoids.png')
        if not args.preview:
            if radius>200 or holes>10000:raise ValueError('More imagery required')
            photo=cv2.inpaint(photo,missing,4,cv2.INPAINT_TELEA)
    water=channel(dom,count,wet)
    offshore(photo,water)
    if args.preview:
        deliver(cv2.resize(photo,None,fx=.15,fy=.15,interpolation=cv2.INTER_AREA),args.root/'HorizonPreview.jpg',quality=94)
        return
    n_water=int(np.count_nonzero(water>128))
    if n_water<1000:raise ValueError('No saltwater support')
    stamp('water',round(n_water*STEP*STEP/1e6,1),'km2')
    attribution=credit(names)+' '+SURVEY_CREDIT
    imagery=attribution+(' '+BAKE_CREDIT if baked else '')
    dom.export(args.root/'Horizon.tif',photo,imagery)
    dom.export(args.root/'HorizonWater.tif',water,attribution)
    deliver(photo,args.pack/'Horizon.jpg',quality=94,subsampling=0,comment=imagery.encode('utf8'))
    deliver(cv2.cvtColor(water,cv2.COLOR_GRAY2RGB),args.pack/'Water.png',compress_level=4)
    results=dict(bounds=dom.bounds,width=dom.w,height=dom.h,spacing=STEP,baked=baked,survey=survey,
        persistent_surfaces=recovered,gap_fill=holes,max_fill_distance=radius,water_pixels=n_water,scenes=names)
    (args.root/'Horizon.json').write_text(json.dumps(results,indent=2)+'\n')
    stamp('finished')
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ['root','pack','region','scenes']:p.add_argument(k,type=Path)
    p.add_argument('--preview',action='store_true')
    p.add_argument('--local',choices=('auto','baked','survey'),default='auto',help='Use one consistent source across all local blocks')
    main(p.parse_args())
