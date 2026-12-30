"""Reconcile legacy ground types with strip and land-cover evidence.

Write new files separately. Source, live survey and historic packs remain
read-only. A replaced page has the same terrain, bridge, roof and water
records, using only corrected surface classes and screened vegetation.
"""
import io,struct,os,argparse,time,collections,json,zlib,sys,shutil
from pathlib import Path
import cv2,numpy as np,shapely as sh
from rasterio.features import rasterize
from rasterio.transform import Affine
from concurrent.futures import ProcessPoolExecutor
from ..terrain import HOME,SRC,OLD,OUT,areas,original,name,stamp,write
from .ground import context,controls
from .. import landuse
from bake.maps import read
from ..surface.sources import source
BASE=SRC.parent
TARGET=areas|original
HEADER=struct.Struct('<8sii')
LINES=struct.Struct('<4I')
def extract(path):
    raw=path.read_bytes()
    sig,x,y=HEADER.unpack_from(raw)
    assert sig==b'OSXC0002' and path.stem==name(x,y),path
    sz=16+400*16
    flags=list(LINES.iter_unpack(raw[16:sz]))
    start=len(raw)-sum(i+m for i,j,k,m in flags)
    assert start>=sz
    addon=raw[sz:start];a=start;pages=[]
    for l,u,k,m in flags:
        pages.append((raw[a:a+l],u,k,raw[a+l:a+l+m]));a+=l+m
    assert a==len(raw)
    return x,y,addon,pages
def encode(x,y,addon,pages):
    z=io.BytesIO();z.write(HEADER.pack(b'OSXC0002',x,y))
    for q,l,k,m in pages:z.write(LINES.pack(len(q),l,k,len(m)))
    z.write(addon)
    for q,l,k,m in pages:z.write(q);z.write(m)
    return z.getvalue()
def view(raw,h,shape):
    offset,count=shape
    return np.frombuffer(raw,'u1',count*h*h,offset).reshape(count,h,h)
def raster(trees,k,x,y,n,m):
    t=trees.get(k)
    if t is None:return np.zeros((n,n),bool)
    sel=t.query(sh.box(x,y,x+n*m,y+n*m))
    if not len(sel):return np.zeros((n,n),bool)
    return rasterize(t.geometries[sel],out_shape=(n,n),transform=Affine(m,0,x,0,m,y),
                     default_value=1,dtype='uint8').view(bool)
def canopy(trees,x,y,observation,step=5,n=484):
    def layer(k):return raster(trees,k,x,y,n,step)
    clear=layer('paved')|layer('port')|layer('yard')|layer('rail')
    flying=layer('green')|layer('safety')
    strong=layer('runway')|layer('hard')|layer('grass')
    neutral=layer('forest')
    canal=layer('pond')
    # Retain evidence of true trees in yards. A neutral-colour row of
    # low sharp returns is more consistent with stored stock or vehicles.
    a,b=observation
    real=((a>b+5)&(a>56))|neutral
    bare=(layer('shore')|layer('rock')|layer('breaker'))&~neutral
    return (strong|canal|bare|(clear&~real)),(clear|flying)&~neutral
def patch(x,y,src,dst,trial=False):
    db,_=read(HOME/'layers',x,y)
    use=landuse.read(x-214,y-214,x+12214,y+12214)
    t=context(x,y,db)
    trees=controls(db,t,use)
    flying=any(k in trees for k in ('grass','restore','hard','green','runway'))
    # At this resolution the middle of a single 10 m colour cell can
    # occupy four 5 m cells. Use a gentle interpolation at the margins.
    seen=source(x,y,trial)
    survey=cv2.resize(seen,(2480,2480))
    east,north,extra,tiles=extract(src)
    assert (x,y)==(east,north)
    changes=collections.Counter()
    for v in range(0,20,4):
        for h in range(0,20,4):
            xx=x+600*h;yy=y+600*v
            ax=h*120+38;ay=v*120+38
            pic=survey[ay:ay+484,ax:ax+484]
            remove,clean=canopy(trees,xx-10,yy-10,(pic[:,:,1].astype('i2'),pic[:,:,0].astype('i2')))
            apply=False
            if flying:
                def layer(k):return raster(trees,k,xx-8,yy-8,1208,2)
                inside=layer('green')
                if inside.any()or any(k in trees and len(trees[k].query(sh.box(xx-8,yy-8,xx+2408,yy+2408)))for k in ('runway','restore','grass','hard')):
                    mow=layer('grass');hard=layer('hard');tarmac=layer('runway');reset=layer('restore')&~layer('road')
                    area=(inside|mow|hard|tarmac|reset)&~layer('forest')
                    apply=True
            saline=None
            if 'breaker' in trees:
                # Mapped foreshore is sparsely vegetated. In bright weather
                # returns from the waves produce a fringe of false reeds,
                # as do steep rock faces that lie just behind the beach.
                bounds=raster(trees,'breaker',xx-32,yy-32,1232,2)
                if bounds.any():
                    near=cv2.dilate(bounds.view('u1'),np.ones((21,21),'u1'))[12:-12,12:-12].view(bool)
                    saline=near&~raster(trees,'forest',xx-8,yy-8,1208,2)
            if not apply and saline is None and not (remove.any()or clean.any()):continue
            for j in range(4):
                for i in range(4):
                    idx=h+i+20*(v+j)
                    packed,length,wet,crop=tiles[idx]
                    if not packed:continue
                    ss=np.s_[120*j:120*j+124,120*i:120*i+124]
                    rr=np.s_[300*j:300*j+308,300*i:300*i+308]
                    field=apply and area[rr].any()
                    tides=saline is not None and saline[rr].any()
                    if not field and not tides and not(remove[ss].any()or clean[ss].any()):continue
                    data=bytearray(zlib.decompress(packed))
                    assert len(data)==length
                    bank,lane,direction=view(data,308,(0,3))
                    woody,=view(data,124,(3*308*308,1))
                    clear=(woody>0)&(woody<64)&(remove[ss]|(clean[ss]&(woody<12)))
                    count=int(np.count_nonzero(clear))
                    dirty=False
                    if tides:
                        # Code 2 is the existing foreshore material. Retain
                        # length, water distance, roads, drains and bridges.
                        line=saline[rr]&(bank>=128)&(bank<=169)&(direction==0)&(lane==0)
                        if line.any():
                            changes['tidal']+=int(line.sum())
                            direction[line]=2;dirty=True
                    if count:
                        changes['woody']+=count
                        woody[clear]=0;dirty=True
                    if field:
                        # Changes refer to the ground. Do not disturb the
                        # water classifier or a mapped road crossing.
                        land=bank>=128
                        select=area[rr]&land
                        if np.any(select):
                            before=lane.copy()
                            on=select&reset[rr]
                            lane[on&(lane>=48)&(lane<=234)]=0
                            lane[select&mow[rr]&(lane<130)]=44
                            lane[select&hard[rr]]=210
                            lane[select&tarmac[rr]]=225
                            dirty|=bool(np.any(before!=lane))
                            changes['hard_removed']+=int(np.count_nonzero((before>130)&(lane<130)))
                            changes['new_surface']+=int(np.count_nonzero(before!=lane))
                            clean_dir=select&(direction>4)
                            if np.any(clean_dir):direction[clean_dir]=0;dirty=True
                            # Remove tractor lines and cereal physics in
                            # the larger mown field, beyond its landing strip.
                            if crop:
                                b=bytearray(zlib.decompress(crop))
                                assert len(b)==3*308*308
                                cover,rim,tone=view(b,308,(0,3))
                                m=select&(cover!=0)
                                if np.any(m):
                                    changes['crop_removed']+=int(np.count_nonzero(m&(cover>=64)))
                                    cover[m]=0;rim[m]=0;tone[m]=0
                                    crop=zlib.compress(b,4)if cover.any()else b''
                                    dirty=True
                    if dirty:
                        changes['pages']+=1
                        tiles[idx]=(zlib.compress(data,4),length,wet,crop)
    if changes['pages']:
        blob=encode(x,y,extra,tiles)
        write(dst,blob)
        changes['difference']=len(blob)-src.stat().st_size
    return dict(changes)
def locate(root,xy,trial):
    tag=name(*xy)+'.pages'
    for d in [OUT,OLD/'XC']+([root/'trial']if trial else []):
        if (d/tag).is_file():return d/tag
    raise FileNotFoundError(tag)
def one(args):
    xy,trial,sig,force=args
    root=BASE/('stage' if trial else 'pack')
    src=locate(root,xy,trial)
    folder=root/'Finished';dst=folder/src.name
    audit=SRC/'revised'/root.name/(src.stem+'.json')
    version=[sig,src.stat().st_size,src.stat().st_mtime_ns]
    if not force and audit.exists():
        old=json.loads(audit.read_bytes())
        if old.get('version')==version and old['bytes']==(dst.stat().st_size if dst.is_file()else 0):return old
    if shutil.disk_usage(root).free<75e9:raise OSError('working storage limit')
    data=patch(*xy,src,dst,trial)
    if not data.get('pages',0)and dst.exists():raise RuntimeError(('stale replacement',str(dst)))
    data.update(x=xy[0],y=xy[1],version=version,bytes=dst.stat().st_size if dst.exists()else 0)
    write(audit,json.dumps(data).encode())
    return data
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true');p.add_argument('--only',nargs='+');p.add_argument('--force',action='store_true')
    p.add_argument('--jobs',type=int,default=3);a=p.parse_args()
    root=BASE/('stage' if a.trial else 'pack')
    (root/'Finished').mkdir(exist_ok=True,parents=True)
    (SRC/'revised'/root.name).mkdir(exist_ok=True,parents=True)
    key=0
    for k in ('__init__','ground','reconcile','widths'):
        key=zlib.crc32(Path(__file__).with_name(k+'.py').read_bytes(),key)
    targets=sorted(TARGET)
    if a.only:targets=[t for t in targets if name(*t)in a.only]
    start=time.monotonic();stats=collections.Counter()
    with ProcessPoolExecutor(a.jobs)as pool:
        for i,v in enumerate(pool.map(one,[(t,a.trial,key,a.force)for t in targets]),1):
            if a.trial:stamp(name(v['x'],v['y']),v.get('pages'),v.get('crop_removed'),v.get('hard_removed'))
            stats.update({k:n for k,n in v.items()if k not in ('version','x','y')})
            if i%30==0 or i==len(targets):stamp('checked',i,'/',len(targets),'in',round(time.monotonic()-start,1),'s',dict(stats))
if __name__=='__main__':main()
