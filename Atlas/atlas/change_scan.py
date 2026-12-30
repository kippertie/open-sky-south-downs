"""Identify stable work from a live, append-only English survey extension.

The collector alone holds the writer lock. Missing range members and all
possible neighbours of an unfinished range are deferred. Recompute each
snapshot on completion and reject any previously used input which moved.
"""
from .revision import *
from .terrain import np,cv2
from rasterio.features import rasterize
from affine import Affine
from shapely.geometry import shape
import hashlib,math,re
sys.path.insert(0,str(HOME/'atlas'))
from ceh import prepare,Local
from types import SimpleNamespace

def grid(kind,request,next_pass=()):
    def files(folder):
        return folder/(kind+'.idx'),folder/(kind+'.tif')
    idx,f=files(EXT/'ceh')
    old_idx,old=files(SRC/'ceh')
    with idx.open('rb')as fp:h=fp.read(4700)
    with old_idx.open('rb')as fp:assert h==fp.read(4700)
    tags={a:b for a,t,n,b in [struct.unpack_from('<HHQQ',h,208+20*i) for i in range(18)]}
    left,north=struct.unpack_from('<dd',h,tags[33922]+24)
    size=((tags[257]+255)//256,(tags[256]+255)//256)
    def off(p):return np.memmap(p,'<u8',mode='r',offset=tags[324],shape=size).copy()
    def count(p):return np.memmap(p,'<u4',mode='r',offset=tags[325],shape=size).copy()
    baseline=off(old);expected=count(idx)
    current=off(f);actual=count(f)
    ready=(current>0)&(actual==expected)&(current+actual<=f.stat().st_size)
    assert (ready[baseline!=0]).all()
    target=rasterize([*request,*next_pass],out_shape=size,transform=Affine(256,0,left,0,-256,north),
                     all_touched=True,dtype='uint8')
    new=(baseline==0)&ready
    waiting=(expected>=1200)&(target>0)&~ready
    error=(current>0)&~ready
    assert not error.any(),(kind,'malformed directories',error.sum())
    # Exactly reproduce the two abutting range plans on a copy of the
    # original offsets. A merged request includes *all* blocks from its
    # first through last tile. A small invalidation halo around each
    # district covers material masks and overlapping elevation nodes.
    src=off(idx)
    table=SimpleNamespace(shape=size,kind=kind,w=left,n=north,src=src,sz=expected,off=baseline.copy())
    pad=waiting.copy()
    plan=np.zeros(size,'u1')
    for phase in (request,next_pass):
        if not phase:continue
        for _,__,k,end,x,y in Local.jobs(table,phase,275000):
            assert 0<end-k<=110 and y>x
            group=slice(k,end)
            plan.ravel()[group]=1
            if not ready.ravel()[group].all():pad.ravel()[group]=True
            table.off.ravel()[group]=1
    assert not (new&~(plan>0)).any(),'unrecognised ranges in the survey extension'
    assert not (waiting&~pad).any()
    take={}
    for x,y in full:
        i=max(0,math.floor((x-left-420)/256));j=max(0,math.floor((north-y-12420)/256))
        u=max(0,math.ceil((x+12420-left)/256));v=max(0,math.ceil((north-y+420)/256))
        sq=np.s_[j:v,i:u]
        take[name(x,y)]=(bool(pad[sq].any()),bool(new[sq].any()),hashlib.sha256(current[sq].tobytes()+actual[sq].tobytes()).hexdigest()[:24])
    stamp(kind,'added',new.sum(),'waiting',waiting.sum(),'net GB pending',round(expected[waiting].sum()/1e9,3))
    return take,int(waiting.sum()),int(new.sum())
def scan(tag,final=False):
    report=NEW/'metrics/revision'
    assert report.is_dir() and re.fullmatch('[a-zA-Z0-9-]+',tag)
    shapes=prepare(HOME.parent/'coverage/countries.geojson')
    later=[]
    for passno in (5,6):
        path=EXT/f'phase{passno}.geojson'
        if passno==6 and not path.is_file():continue
        if passno==6 and final:
            assert (EXT/'ready.dtm').exists() and (EXT/'ready.dsm').exists()
        destination=shapes if passno==5 else later
        destination.extend((shape(e['geometry']),int(e['properties']['priority']))for e in json.loads(path.read_bytes())['features'])
    a,aw,ac=grid('dtm',shapes,later);b,bw,bc=grid('dsm',shapes,later)
    sc=report/'scotland.list'
    upland=set(sc.read_text().split())if sc.is_file()else set()
    approach=report/'approaches.list'
    extra=set(approach.read_text().split()) if approach.is_file() else set()
    future=report/'future-scotland.txt'
    north=report/'extra-scotland.list'
    more=set(north.read_text().split()) if north.is_file()else set()
    reserved=set(future.read_text().split()) if future.is_file() else set()
    if final:assert not aw+bw and upland and extra and (not reserved or more)
    assert more<=reserved
    unsettled=set() if more else reserved.copy()
    # Tie each revised district to its exact source-grid registration.
    # Clipped half-metre scenes use native samples even at an odd edge.
    from .registered_grid import half_grid
    from .terrain import intersects
    clipped=[rec['bounds'] for rec in json.loads((NEW/'scotland/footprints.json').read_bytes())
             if half_grid(rec['bounds'],(rec['metre'],)*2)]
    ready={}
    for x,y in full:
        key=name(x,y)
        if not extra and y>=510000:unsettled.add(key)
        if a[key][0] or b[key][0] or (not upland and y>=510000):
            unsettled.add(key)
            continue
        if key in reserved and not more:continue
        if key in upland or key in extra or key in more or a[key][1]or b[key][1]:
            ready[key]=[a[key][2],b[key][2],int(key in upland)+2*int(key in extra)+4*int(key in more)]
            if any(intersects((x-200,y-200,x+12200,y+12200),footprint) for footprint in clipped):
                ready[key].append('half-cell-1')
    changes=set(ready)
    scanned=0
    superseded=set()
    for path in report.glob('*.used'):
        info=json.loads(path.read_bytes())
        scanned+=len(info)
        for k,v in info.items():
            if v==ready.get(k):changes.discard(k)
            else:superseded.add(k)
    # A future imagery pass may start in settled districts. Keep a district
    # quarantined while its own survey or housing is still being built.
    write(report/(tag+'.pending'),('\n'.join(sorted(unsettled|changes))+'\n').encode())
    stamp('awaiting inputs',len(unsettled),'revised again',len(changes&superseded))
    write(report/(tag+'.ready'),json.dumps({s:ready[s] for s in sorted(changes)}).encode())
    write(report/(tag+'.list'),('\n'.join(sorted(changes))+'\n').encode())
    write(report/(tag+'.json'),json.dumps(ready,sort_keys=True).encode())
    stamp('ready',len(ready),'Scottish',len(upland|extra|more),'prior',scanned,'new',len(changes),'of',len(full))
    if final:write(report/'updated.list',('\n'.join(sorted(ready))+'\n').encode())
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('tag')
    p.add_argument('--final',action='store_true')
    a=p.parse_args();scan(a.tag,a.final)

