"""Choose high-visibility survey gaps after the cross-country extension.

Only selection polygons for the UKCEH tiles are retained. Current AIP
overlays, priority grids and flight evidence are all strictly build-side.
"""
import numpy as np,cv2,json,struct,sys,argparse
from types import SimpleNamespace
from rasterio.features import rasterize,shapes
from rasterio.transform import Affine
from shapely.geometry import shape,mapping
from .terrain import SRC,HOME,name,full,write,stamp
from .room import census,region
from .sight_review import ground
sys.path.insert(0,str(HOME/'atlas'))
from ceh import prepare,Local

base=SRC.parent/'extension'
grid=Affine(600,0,64000,0,600,-4200)
def prediction(kind,extra):
    # Account for whole contiguous ranges, including the data between
    # requested source tiles. Use the original index read-only. No interaction
    # with the sparse images being written by a separate collection.
    idx=SRC/'ceh'/(kind+'.idx')
    with idx.open('rb')as fd:h=fd.read(4700)
    fields={k:v for k,j,n,v in (struct.unpack_from('<HHQQ',h,208+20*i)for i in range(18))}
    size=((fields[257]+255)//256,(fields[256]+255)//256)
    west,north=struct.unpack_from('<dd',h,fields[33922]+24)
    def get(f,t,k):return np.memmap(f,t,mode='r',offset=fields[k],shape=size)
    off=get(idx.with_suffix('.tif'),'<u8',324).copy()
    table=SimpleNamespace(w=west,n=north,shape=size,kind=kind,src=get(idx,'<u8',324),sz=get(idx,'<u4',325),off=off)
    for _,__,l,u,x,y in Local.jobs(table,extra,275000):
        off.ravel()[l:u]=1
    return table

def polygons(mask):
    return [(shape(p).buffer(0),6)for p,_ in shapes(mask.astype('u1'),mask=mask,transform=grid)]

def main():
    p=argparse.ArgumentParser()
    p.add_argument('--cuts',nargs='+',type=float,default=(.49,.46,.43,.4,.37,.34,.3,.24,0.))
    p.add_argument('--save',action='store_true')
    a=p.parse_args()
    assert not a.save or len(a.cuts)==1
    previous=[(shape(e['geometry']),5)for e in json.loads((base/'phase5.geojson').read_bytes())['features']]
    request=prepare(HOME.parent/'coverage/countries.geojson')+previous
    groundfiles=[prediction(k,request) for k in ('dtm','dsm')]
    land,missing,old,o,l,wood=census()
    mask=region('England',land.shape)
    on=rasterize(previous,out_shape=land.shape,transform=grid,dtype='uint8')>0
    missing*=mask&~on
    griddata=SRC/'metrics/sightline'
    from .current_vista import load
    usual,reserved=load(griddata)
    low=.76*usual['low']+.24*reserved['low']
    high=.76*usual['high']+.24*reserved['high']
    access,visible=.76*usual['vista']+.24*reserved['vista']
    # Protect launch and landing proximity, high-relief ground and woodland
    # silhouettes. Road and route coverage remains on through controlled
    # shelves where the ground is visible from elsewhere.
    primary=missing>.02
    h,b=ground()
    relief=np.minimum(1.,cv2.resize((b-h)/50,(1080,1700))).clip(0,1)
    flow=np.minimum(1.,np.log1p(cv2.GaussianBlur((o+1.25*l).astype('f4'),(0,0),1.1))/np.log(6.))
    local=np.maximum(0.,1.-old['near']/23.)
    extent=np.minimum(1,visible*1.48)
    score=.15*low+.29*high+.09*access+.18*extent+.11*relief+.05*wood+.17*flow+.13*local
    score=cv2.GaussianBlur(score,(0,0),1.78)
    critical=((old['near']<=10)|(old['edge']<12)|(o+l>2)) & primary
    stamp('open area',round(.36*(access*missing).sum()),'visible',round(.36*(extent*missing).sum()),'km2 equiv of',round(missing.sum()*.36),'km2 remaining',
          'flight km',round((l*missing).sum()),round((o*missing).sum()))
    stamp('score',np.percentile(score[primary],[0,10,20,50,70,90,99,100]).round(3))
    for cut in a.cuts:
        selected=cv2.morphologyEx((score>=cut).astype('u1'),cv2.MORPH_OPEN,np.ones((5,5),'u1')).astype(bool)
        selected|=critical
        target=cv2.dilate((primary&selected).astype('u1'),np.ones((3,3),'u1'))
        target=cv2.morphologyEx(target,cv2.MORPH_CLOSE,np.ones((5,5),'u1'))>0
        zones=polygons(target)
        if not zones:continue
        jobs=[job for table in groundfiles for job in Local.jobs(table,zones,275000)]
        size=sum(y-x for *_,x,y in jobs)
        square=target.reshape(85,20,54,20).sum((1,3))
        chosen=missing*target
        stamp(cut,'km2',round(.36*chosen.sum()),'km of tracks',round((l*chosen).sum()),round((o*chosen).sum()),
              'districts',np.count_nonzero(square),'GB',round(size/1.e9,3),'transfer + overhead, hours',round(max(len(jobs)*.26,size/6.4e6)/3600,2))
        if a.save:
            assert not (base/'phase6.geojson').exists()
            write(base/'phase6.geojson',json.dumps(dict(type='FeatureCollection',features=[
                dict(type='Feature',geometry=mapping(geom),properties=dict(priority=priority))
                for geom,priority in zones])).encode())
            write(base/'phase6.budget',json.dumps(dict(expected_bytes=size,cutoff=cut,km2=float(.36*chosen.sum()))).encode())

if __name__=='__main__':main()
