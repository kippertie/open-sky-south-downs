"""Private planning pass for a second swathe of paired 1 m LiDAR.
Coalesce the aggregate workload into broad contiguous survey areas for
efficient COG reads. Only terrain and derived canopy enter the release.
"""
from pathlib import Path
import argparse,json,time,os
import numpy as np, cv2,shapely as sh
from shapely.geometry import shape,mapping
from rasterio.features import rasterize,shapes
from rasterio.transform import Affine
from english import country
from ceh import Local,prepare,stamp
src=Path(os.environ['XC_CACHE'])
priority=src/'priority'
border=Path('../coverage/countries.geojson')
def regions(thresh):
    f=np.load(priority/'interest.npz')
    val=f['low'];h=f['high'];traffic=f['traffic']
    yy,xx=np.indices(val.shape,dtype='f4')
    x=64.3+.6*xx;y=-3.9+.6*yy
    tr=Affine(600,0,64000,0,600,-4200)
    england=country(border,'England').simplify(160,preserve_topology=False).buffer(700,quad_segs=2)
    land=rasterize([(england,1)],out_shape=x.shape,transform=tr,all_touched=True,dtype='uint8')>0
    def within(points,radius):
        result=np.zeros(x.shape,'u1')
        for p in points:
            i,j=(round((p[0]-64.3)/.6),round((p[1]+3.9)/.6))
            cv2.circle(result,(i,j),int(round(radius/.6)),1,-1)
        return result>0
    # Ground and lobe imagery in the coastal lee and across all the
    # Isle of Wight, not just the windward cliff strip.
    coast=((x>=427)&(x<=467)&(y>73)&(y<98))|((x>=376)&(x<=407)&(y>74)&(y<87))
    def buffered(file,width):
        obj=json.load(open(file))
        return rasterize([(sh.LineString(np.array(e['line'])*1000).buffer(1000*width),1)for e in obj],
            out_shape=x.shape,transform=tr,all_touched=True,dtype='uint8')>0
    home=within([(467.8,143.6)],12.6)
    # The original 31 tiles predate the 5 m project archive. Include the
    # full legacy site where it is covered by the source surface pair.
    for a,b in sorted(set(map(tuple,json.load(open('extent.json'))))-set(map(tuple,json.load(open('region.json'))))):
        i,j=(a-64000)//600,(b+4200)//600
        home[j:j+20,i:i+20]=True
    selected=within([(467.8,143.6),(391,201),(485,221),(406,382),(595,149),(451.5,481.8),(340,291),
                     (445,158),(475,188),(528,141),(432,374),(456,416),(414,154),(395,210)],6.3)
    must=coast|home|selected|(f['near']<=4.8)|buffered('atlas/belts.json',5.6)|buffered('atlas/uplands.json',3.4)
    # Preserve entire ridge systems and the high-value overlap between
    # flight demand, club proximity and visibility in the broader area.
    # Smooth the heat scores to avoid scattered pollock-like allocations.
    log=np.log1p(cv2.GaussianBlur(traffic.astype('f4'),(0,0),2.2))
    q=.58*val+.19*h+.23*np.clip(log/np.log(90),0,1)
    a=np.load(priority/'density.npz')['n'][1]
    lasham=cv2.remap(a.astype('f4'),63.8+xx*.6,yy*.6-.2,cv2.INTER_LINEAR)
    q+=.075*np.minimum(1,np.log1p(cv2.GaussianBlur(lasham,(0,0),4))/np.log(50))
    q=cv2.GaussianBlur(q,(0,0),1.3)
    mask=cv2.morphologyEx((q>thresh).astype('u1'),cv2.MORPH_CLOSE,np.ones((9,9),'u1'))
    mask=cv2.morphologyEx(mask,cv2.MORPH_OPEN,np.ones((5,5),'u1'))
    base=((mask!=0)|must)&land
    print('matched',round(base.sum()*.36),'km²','ridge, site and coast',round((must&land).sum()*.36),flush=True)
    for label,n in zip(['sites','Lasham'],np.load(priority/'density.npz')['km']):
        mask=cv2.remap(base.astype('f4'),*np.meshgrid((np.arange(710,dtype='f4')-63.8)/.6,(np.arange(1040,dtype='f4')+.2)/.6),cv2.INTER_LINEAR)
        print(label,'survey vicinity',round(np.sum(mask*n)/n.sum()*100,1),'% of sample distance in UK grid, before Welsh and Scottish detail')
    signal=base.astype('u1')
    signal[base&(q>=.82)]=3
    signal[base&must]=4
    signal[(coast|home)&base]=5
    # Repeat high priority areas on top of a small number of coarse whole
    # polygons to avoid small holes. Omit small offshore islands.
    extra=[]
    for level in [1,3,4,5]:
        items=(signal>=level).astype('u1')
        for geo,v in shapes(items,mask=items,transform=tr):
            obj=shape(geo).simplify(290,preserve_topology=True)
            if obj.area>=.35e6:extra.append((obj,level))
    for e in json.load(open(src/'towns/missing.geojson'))['features']:
        p=shape(e['geometry'])
        if p.intersects(england):extra.append((p,6))
    return extra
def estimate(extra,third=False):
    prev=prepare(border)
    if third:
        # Simulate the outstanding transfers before planning the next
        # area. Do not acquire the active downloader's lock or write to
        # its sparse rasters. Only the two immutable directories are read.
        prev.extend((shape(e['geometry']),int(e['properties']['priority']))
                for e in json.load(open(priority/'phase2.geojson'))['features'])
    total=0
    for k in ('dtm','dsm'):
        import rasterio as rio
        f=object.__new__(Local);f.root=src/'ceh';f.kind=k
        with rio.open(f.root/(k+'.tif'))as r:
            f.w,_,_,f.n=r.bounds;f.shape=((r.height+255)//256,(r.width+255)//256)
        d=f.root/(k+'.idx');n=np.prod(f.shape)
        f.src=np.memmap(d,'<u8',mode='r',offset=4700,shape=f.shape)
        f.sz=np.memmap(d,'<u4',mode='r',offset=4700+n*8,shape=f.shape)
        f.off=np.zeros(f.shape,'u1')
        base=f.jobs(prev,275000 if third else 250000)
        for u,v,i,j,*_ in base:f.off.ravel()[i:j]=1
        jobs=f.jobs(prev+extra,275000)
        total+=sum(y-x for *_,x,y in jobs)
    stamp('phase 3 estimated combined' if third else 'phase 2 estimated combined',round(total/1e9,3),'GB')
    return total
def output(dst,extra):
    data=dict(type='FeatureCollection',features=[dict(type='Feature',properties=dict(priority=v),geometry=mapping(p))for p,v in extra])
    tmp=dst.with_suffix('.new');tmp.write_text(json.dumps(data,separators=(',',':')));tmp.replace(dst)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--score',type=float,default=.65)
    p.add_argument('--write',action='store_true')
    p.add_argument('--third',action='store_true',help='use existing second phase as a baseline')
    a=p.parse_args()
    extra=regions(a.score)
    estimate(extra,a.third)
    if a.write:output(priority/('phase3.geojson' if a.third else 'phase2.geojson'),extra)
