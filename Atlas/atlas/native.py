"""Compact native-resolution ground and canopy for ridges and airfields.

Each file covers one 12 km block and contains independent zlib streams.
The 601 x 601 south-first node elevations are quantised at 2.5 cm. They
are taken from 1 m bare-earth surveys with four cell centres around each
node and differenced along rows. The 600 x 600 vegetation field carries
measured first returns at the source cell centres. Both reserve 0 for
missing data. The canopy's 1 code denotes a measured open cell.
"""
from pathlib import Path
import argparse,json,sys,time,zlib,os,struct,io,functools,shutil
from concurrent.futures import ThreadPoolExecutor
import rasterio as rio, numpy as np,cv2,shapely as sh
from rasterio.features import rasterize
from rasterio.transform import Affine
from rasterio.windows import Window
if __package__:from .terrain import HOME,SRC,OUT,OLD,areas,legacy,name,write,stamp,scottish,intersects,rect,sample_area,cover
else:from terrain import HOME,SRC,OUT,OLD,areas,legacy,name,write,stamp,scottish,intersects,rect,sample_area,cover
from bake.maps import read
WIDTH=601
PAYLOAD=2*601*601+600*600
HEADER=16+400*4
fmt='<8sii'
def slot(x,y):return (x-64000)//600,(y+4200)//600
def full_blocks(k):
    f=SRC/'ceh'/f'{k}.tif'
    with rio.open(f)as r:
        z=np.memmap(f,'<u8',mode='r',offset=4700,shape=((r.height+255)//256,(r.width+255)//256))
        l,b,e,n=r.bounds
        return (z!=0).astype('u1'),l,n
def coverage(scots,welsh):
    # A conservative work list. Final inclusion uses the scanned samples,
    # not the footprint rectangles or the presence of a TIFF directory.
    paired=np.zeros((1700,1080),'u1')
    y,x=np.indices(paired.shape)
    a=(x*600+64300).astype('f4');b=(y*600-3900).astype('f4')
    for k in ['dtm','dsm']:
        q,l,t=full_blocks(k)
        hit=cv2.dilate(q,np.ones((3,3),'u1'))
        paired+=cv2.remap(hit,(a-l)/256-.5,(t-b)/256-.5,cv2.INTER_NEAREST)
    mask=(paired>=1)
    if welsh:
        mask|=(a>164000)&(a<357000)&(b>163000)&(b<398000)
    for pair in scots:
        if pair['dtm']['metre']>1:continue
        left,bot,right,top=pair['dtm']['bounds']
        i,j=slot(left,bot);u,v=slot(right,top)
        mask[max(0,int(j)):int(v)+1,max(0,int(i)):int(u)+1]=True
    return mask
def candidates(scots,welsh,scope):
    support=coverage(scots,welsh)
    with np.load(SRC/'priority/interest.npz') as f:
        low=f['low'];belt=f['belt']>0;near=f['near'];edge=f['edge']
        aim=(low>=.66)|(near<=6.5)|belt|(edge<6.)
    if scope=='all':aim[:]=True
    # During the first pass almost all requested English 1m strips are
    # priority areas even when traffic is sparse. Wider Welsh coverage
    # is explicitly selected by visibility, ridge and airfield demand.
    ceh=coverage([],False)
    aim|=ceh
    if scope=='trial':aim=support.copy()
    targets={}
    for xy in sorted(areas|legacy,key=lambda k:(k[1],k[0])):
        x,y=xy;i,j=slot(x,y)
        eligible=support[j:j+20,i:i+20]&aim[j:j+20,i:i+20]
        if eligible.any():
            # Original 24 x 9 km Downs mesh has its own source and LOD.
            for v,u in zip(*np.nonzero(eligible)):
                if 502000<=x+u*600<526000 and 108000<=y+v*600<117000:eligible[v,u]=False
            if eligible.any():targets[xy]=eligible.copy()
    return targets
def intensity(a):return int(np.count_nonzero(np.isfinite(a)))
def ceh(d,x,y,n):
    out=np.full((n,n),np.nan,'f4')
    i=int(x-d.bounds.left);j=int(d.bounds.top-y-n)
    l=max(0,i);b=max(0,j);u=min(i+n,d.width);v=min(j+n,d.height)
    if u>l and v>b:
        r=d.read(1,window=Window(l,b,u-l,v-b))
        a=r.astype('f4')*.001
        a[(r<=-100000)|(r>=1490000)]=np.nan
        out[n-v+j:n-b+j,l-i:u-i]=a[::-1]
    return out
def scan(d,x,y,n):
    from atlas.registered_grid import adjusted,project,half_grid,clipped
    if half_grid(d.bounds,d.res):return clipped(d,x,y,n)
    if adjusted(d):return project(d,x,y,n)
    out=np.full((n,n),np.nan,'f4')
    q=sample_area(d,x,y,n,n,1)
    if q is not None:
        sl,z=q;out[sl]=z
    return out
def survey(x,y,n,dtm,dsm,wal,scots):
    g=ceh(dtm,x,y,n);t=ceh(dsm,x,y,n)-g
    def merge(a,b):
        ok=np.isfinite(a)
        g[ok]=a[ok]
        t[ok]=np.nan
        if b is not None:
            ok&=np.isfinite(b)
            t[ok]=b[ok]-a[ok]
    if wal and intersects((x,y,x+n,y+n),wal[0].bounds):
        merge(*[scan(d,x,y,n)for d in wal])
    for pair in scots:
        if pair['dtm']['metre']>1 or not intersects((x,y,x+n,y+n),pair['dtm']['bounds']):continue
        def block(k):
            if k not in pair or pair[k]['metre']>1:return None
            with rio.open(SRC/'scotland'/pair[k]['path'])as d:return scan(d,x,y,n)
        merge(block('dtm'),block('dsm'))
    return g,t
def slice_set(tree,k,area):
    if k not in tree:return np.empty(0,object)
    t=tree[k];return t.geometries[t.query(area)]
def material(x,y,n,g,t,trees):
    cell=sh.box(x,y,x+n,y+n)
    transform=Affine(1,0,x,0,1,y)
    def mark(keys,grow=0):
        arrays=[]
        for k in keys:
            q=slice_set(trees,k,cell)
            if len(q):arrays.extend(q)
        if not arrays:return np.zeros((n,n),'u1')
        if grow:arrays=sh.buffer(arrays,grow,quad_segs=1)
        return rasterize(arrays,out_shape=(n,n),dtype='uint8',transform=transform)
    # Suppress buildings, rock returns, traffic and narrow isolated
    # artefacts. Keep the actual crown peak and the width of a hedge.
    known=np.isfinite(t)
    h=np.nan_to_num(t,nan=0).clip(0,31.75)
    elevated=(h>=1.06).astype('u1')
    count=cv2.boxFilter(elevated,-1,(3,3),normalize=False)
    elevated[count<3]=0
    h[(elevated==0)]=0
    ground=np.nan_to_num(g,nan=0)
    step=cv2.dilate(ground,None)-cv2.erode(ground,None)
    rock=(step>=2.95)
    # Mask genuine building and annex footprints from both surveys,
    # including small structures absent from the generalised OS polygons.
    roof=cv2.dilate(mark([71,72,171]),np.ones((3,3),'u1'))>0
    water=mark([46,73,78])!=0
    mask=rock|roof|water
    if any(k in trees for k in ('breaker','shore','rock')):
        exposed=mark(['breaker','shore','rock'])>0
        mask|=exposed&~(mark(['forest'])>0)
        if 'breaker' in trees:
            close=cv2.dilate(mark(['breaker']),np.ones((51,51),'u1'))>0
            mask|=close&(step>1.59)&(h<6.75)
    # Narrow linear returns on a crossing are likely to be lamps or a
    # parapet. Vehicles should not turn into trees on the running surface.
    if 172 in trees:mask|=mark([172])>0
    if 173 in trees:mask|=(mark([173])>0)&(h<4.8)
    if 40 in trees:mask|=(mark([40])>0)&(h<7.5)
    if 27 in trees:mask|=mark([27],2.5)>0
    if 49 in trees:mask|=(mark([49])>0)&(step>1)
    # An open area of industrial or airfield hardstanding can contain
    # stacked goods and vehicles. Treat a mapped wood or a mature verge
    # as positive counter-evidence. Keep measured roof clearances intact.
    if 'safety' in trees:mask|=mark(['safety'])>0
    if 'runway' in trees:mask|=mark(['runway'])>0
    if 'green' in trees:mask|=(mark(['green'])>0)&(h<7.5)
    if any(k in trees for k in ('paved','port','yard','rail')):
        neutral=mark(['forest'])>0
        openyard=(mark(['paved','rail','yard'])>0)&(h<6.05)
        port=mark(['port'])>0
        mask|=(openyard|port)&~neutral
    h[mask]=0.
    # An outlier at the crown margin must not become a 30 m spire.
    smooth=cv2.medianBlur(h,3)
    h=np.minimum(h,smooth+np.maximum(1.8,.45*smooth))
    h[h<1.06]=0.
    return np.where(known,np.rint(h*8)+1,0).astype('u1')
def encode(g,canopy):
    assert g.shape==(602,602) and canopy.shape==(600,600)
    ok=np.isfinite(g)
    def four(a):return (a[:-1,:-1]+a[1:,:-1])+(a[:-1,1:]+a[1:,1:])
    cnt=four(ok.astype('u1'));z=four(np.nan_to_num(g))/np.maximum(1,cnt)
    h=np.where(cnt,np.clip(np.rint((z+100.)*40.),1,65535),0).astype('<u2')
    h[:,1:]=np.diff(h,axis=1)
    return zlib.compress(h.tobytes()+canopy.tobytes(),4)
def decode(data):
    payload=zlib.decompress(data)
    assert len(payload)==PAYLOAD
    grid=np.frombuffer(payload,'<u2',count=601*601).reshape(601,601).cumsum(1,dtype='<u2')
    height=np.where(grid,grid*.025-100.,np.nan)
    veg=np.frombuffer(payload,'u1',offset=2*601**2).reshape(600,600)
    return height,veg
def generate(dst,xy,flags,scots,wal):
    t0=time.monotonic();x,y=xy
    p=dst/(name(x,y)+'.fine')
    data={};count=0;covered=0;paired=0;woody=0
    db,_=read(HOME/'layers',x,y)
    trees={k:sh.STRtree(a[0])for k,a in db.items()if k in (27,40,46,49,71,72,73,78)}
    from atlas.houses.read_roofs import read as outlines
    roofs,meta=outlines(x,y)
    if len(roofs):
        roofs=roofs[(sh.area(roofs)>6.) & (meta[:,0]!=0)]
        if len(roofs):trees[171]=sh.STRtree(roofs)
    bridges=[];routes=[]
    for code,width in [(1,5.4),(2,4.95),(3,3.94),(4,3.1),(5,2.82),(6,2.55),(7,2.43),(8,1.85),(9,1.23),(16,1.72),(17,3.15),(18,3.04),(19,2.91)]:
        if code not in db:continue
        lines,_,tags,_=db[code]
        good=(tags&2)==0;is_bridge=(tags&4)!=0
        bridges.extend(sh.buffer(lines[good&is_bridge],width+1.44,quad_segs=2))
        routes.extend(sh.buffer(lines[good&~is_bridge],max(.93,width-.54),quad_segs=2))
    if bridges:trees[172]=sh.STRtree(bridges)
    if routes:trees[173]=sh.STRtree(routes)
    from atlas.turf.ground import controls,context
    from atlas import landuse
    extra=controls(db,context(x,y,db),landuse.read(x-16,y-16,x+12016,y+12016))
    trees.update({k:t for k,t in extra.items()if k in ('forest','paved','rail','yard','port','green','safety','runway','breaker','shore','rock')})
    del db,roofs,meta
    with rio.open(SRC/'ceh/dtm.tif')as d,rio.open(SRC/'ceh/dsm.tif')as s:
        for b in range(0,20,4):
            for l in range(0,20,4):
                sub=flags[b:b+4,l:l+4]
                if not sub.any():continue
                ax=x+l*600-8;ay=y+b*600-8;n=2416
                g,t=survey(ax,ay,n,d,s,wal,scots)
                if intensity(g)<1600:continue
                h=material(ax,ay,n,g,t,trees)
                for j,i in zip(*np.nonzero(sub)):
                    a=8+i*600;o=8+j*600
                    core=g[o:o+600,a:a+600];valid=intensity(core)
                    if valid<1800:continue
                    # Do not spend space on unbroken returns over open sea.
                    uid=int(l+i+20*(j+b))
                    sea=np.count_nonzero(cover(ax+a,ay+o,30,30,20)==0)
                    if sea>=899 and np.nanmax(core)<1.8:continue
                    can=h[o:o+600,a:a+600]
                    data[uid]=encode(g[o-1:o+601,a-1:a+601],can)
                    covered+=valid;paired+=int((can>0).sum());woody+=int((can>12).sum());count+=1
    out=io.BytesIO()
    out.write(struct.pack(fmt,b'OSNATV01',x,y))
    out.write(struct.pack('<400I',*[len(data.get(i,b''))for i in range(400)]))
    for k in sorted(data):out.write(data[k])
    rec=dict(x=x,y=y,offered=int(flags.sum()),pages=count,coverage=covered,returns=paired,woody=woody,bytes=out.tell(),seconds=round(time.monotonic()-t0,2))
    write(p,out.getvalue())
    return rec
def directory(path):
    with path.open('rb')as f:magic,x,y,*length=struct.unpack('<8sii400I',f.read(HEADER))
    if magic!=b'OSNATV01'or sum(length)+HEADER!=path.stat().st_size:raise ValueError(path)
    return x,y,length
def index(dst,screen=None):
    table={};seen=0;total=0;locations=set()
    for p in sorted(dst.glob('*.fine')):
        x,y,a=directory(p)
        if (x,y)not in areas|legacy:raise ValueError(p)
        if not any(a):continue
        seen+=sum(1 for z in a if z)
        total+=p.stat().st_size
        table[(x,y)]=len(a)
        for i,k in enumerate(a):
            if k:locations.add((x+(i%20)//2*1200,y+(i//20)//2*1200))
    buf=struct.pack('<8sII',b'OSHILL01',len(table),seen)
    buf+=b''.join(struct.pack('<ii',*p)for p in sorted(table))
    write(dst/'Index.bin',buf)
    if screen:
        write(screen,json.dumps([[x/1000,y/1000]for x,y in sorted(locations)],separators=(',',':')).encode())
    stamp('packed',len(table),'tiles',seen,'pages',round(seen*.36,1),'km2 footprint',round(total/1e9,3),'GB')
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--dst',type=Path,default=OUT.parent/'Ridges')
    p.add_argument('--scope',choices=['trial','priority','all'],default='priority')
    p.add_argument('--welsh',action='store_true');p.add_argument('--scots',action='store_true')
    p.add_argument('--force',action='store_true');p.add_argument('--only',nargs='+');p.add_argument('--jobs',type=int,default=2)
    p.add_argument('--screen',type=Path);p.add_argument('--index',action='store_true')
    a=p.parse_args()
    a.dst.mkdir(exist_ok=True,parents=True)
    if a.index:return index(a.dst,a.screen)
    root=SRC/'native'/a.dst.parent.name;root.mkdir(exist_ok=True,parents=True)
    sc=[g for g in scottish() if g['dtm']['metre']<=1] if a.scots else []
    todo=candidates(sc,a.welsh,a.scope)
    jobs=[b for b in todo if (not a.only or name(*b)in a.only) and (a.force or not(a.dst/(name(*b)+'.fine')).is_file())]
    stamp('plan',len(jobs),'blocks',round(sum(int(todo[t].sum())for t in jobs)*.36,2),'km2')
    def render(t):
        if shutil.disk_usage(a.dst).free<150*10**9:raise IOError('scratch reserve')
        with rio.Env(GDAL_CACHEMAX=96*1024**2):
            wal=[]
            if a.welsh and intersects(rect(t),(164990,163990,356005,397010)):
                wal=[rio.open(SRC/'wales'/f'wales_{k}.tif')for k in ['dtm','dsm']]
            result=generate(a.dst,t,todo[t],sc,wal)
            for d in wal:d.close()
        write(root/(name(*t)+'.json'),json.dumps(result).encode())
        stamp('native',*t,result['pages'],round(result['coverage']*1.e-6,2),'km2',result['bytes'],result['seconds'])
    with ThreadPoolExecutor(a.jobs)as pool:list(pool.map(render,jobs))
    index(a.dst,a.screen)
if __name__=='__main__':main()
