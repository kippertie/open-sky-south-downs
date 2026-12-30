"""Download user-selected English ridges and glider fields as sparse, local 1 m GeoTIFFs.

Uses range subsets of the two large UKCEH tiled BigTIFFs. The source tiles are
already compressed and horizontally differenced. Retain their payload intact,
rebuild the offset and size tables, and omit overviews. Empty blocks are NoData.
Run from the project root, with precomputed BNG target geometries.
"""
from pathlib import Path
from concurrent.futures import ThreadPoolExecutor
import struct, time, zlib, argparse, sys, json, os, fcntl, hashlib
import numpy as np, requests, rasterio as rio
from rasterio.features import rasterize
from rasterio.transform import Affine
from shapely.geometry import LineString,Point
from shapely.ops import unary_union
from english import country
URL='https://catalogue.ceh.ac.uk/datastore/eidchub/34443359-64c0-4909-9f27-bb5d47f1153f/merged_engwal_{}.tif'
M=1024*1024
def stamp(*args):print(time.strftime('%F %T'),*args,flush=True)
def pull(session,layer,x,y):
    for a in range(9):
        try:
            with session.get(URL.format(layer),headers={'Range':f'bytes={x}-{y-1}','Accept-Encoding':'identity'},timeout=(15,60),stream=True)as r:
                if r.status_code!=206 or not r.headers.get('Content-Range','').startswith(f'bytes {x}-{y-1}/'):raise ValueError((r.status_code,r.headers.get('Content-Range')))
                b=r.content
                if len(b)==y-x:return b
                raise ValueError(len(b))
        except Exception as e:
            stamp('delay',layer,a,e);time.sleep(min(300,6*(2**a)))
    raise RuntimeError((layer,x,y))
class Local:
    def __init__(self,root,kind,session):
        self.root=root;self.kind=kind;self.session=session
        ix=root/f'{kind}.idx';path=root/f'{kind}.tif'
        # Both full-res tile directories fit inside the first 70 MB.
        if not ix.exists() or ix.stat().st_size<69745700:
            p=ix.with_suffix('.new');p.write_bytes(pull(session,kind,0,93012180));p.replace(ix)
        with ix.open('rb')as s: h=bytearray(s.read(4700))
        assert h[:4]==b'II+\0' and struct.unpack_from('<Q',h,8)[0]==200
        assert struct.unpack_from('<Q',h,200)[0]==18
        fields=[struct.unpack_from('<HHQQ',h,208+20*i)for i in range(18)]
        d={a:o for a,b,c,o in fields}
        assert d[322]==256 and d[323]==256 and d[259]==8 and d[317]==2 and d[339]==2
        self.shape=((d[257]+255)//256,(d[256]+255)//256)
        size=self.shape[0]*self.shape[1]
        assert d[324]==4700 and d[325]==4700+8*size
        self.w,self.n=struct.unpack_from('<dd',h,d[33922]+24)
        self.src=np.memmap(ix,'<u8',mode='r',offset=d[324],shape=self.shape)
        self.sz=np.memmap(ix,'<u4',mode='r',offset=d[325],shape=self.shape)
        if not path.exists():
            # Remove COG-specific hints, overview pointer and subsequent directories.
            h[16:200]=bytes(184)
            h[568:576]=bytes(8)
            h[764:]=bytes(4700-764)
            tmp=path.with_suffix('.new')
            with tmp.open('wb')as out:out.write(h);out.truncate(4700+size*12)
            tmp.replace(path)
        self.file=path.open('r+b',buffering=0)
        fcntl.flock(self.file,fcntl.LOCK_EX|fcntl.LOCK_NB)
        self.off=np.memmap(path,'<u8',mode='r+',offset=d[324],shape=self.shape)
        self.cnt=np.memmap(path,'<u4',mode='r+',offset=d[325],shape=self.shape)
        with rio.open(path) as r:
            assert r.crs.to_epsg()==27700 and r.res==(1,1)and r.nodata==-2147483648
        self.file.seek(0,2)
    def jobs(self,shapes,gap):
        zones=rasterize(shapes,out_shape=self.shape,transform=Affine(256,0,self.w,0,-256,self.n),all_touched=True,dtype='uint8')
        use=(zones>0)&(self.sz>=1200)&(self.off==0)
        idx,=np.nonzero(use.ravel())
        if not len(idx):return []
        so=self.src.ravel();sz=self.sz.ravel()
        ix=np.flatnonzero((so[idx[1:]]-so[idx[:-1]]-sz[idx[:-1]]>gap)|(idx[1:]-idx[:-1]>50))+1
        groups=np.split(idx,ix)
        res=[]
        for p in groups:
            a=int(p[0]);b=int(p[-1])+1
            for k in range(a,b,110):
                end=min(b,k+110)
                xo=int(so[k]);yo=int(so[end-1])+int(sz[end-1])
                res.append((-int(zones.ravel()[k:end].max()),-k,k,end,xo,yo))
        stamp(self.kind,'planned',len(idx),'blocks',round(len(idx)*.065536),'km2',len(res),'ranges',round(sum(y-x for *_,x,y in res)/1e9,3),'GB')
        return sorted(res)
    def save(self,job):
        priority,_,k,end,x,y=job
        data=pull(self.session,self.kind,x,y)
        rr=slice(k,end);offs=self.src.ravel()[rr]-x;sizes=self.sz.ravel()[rr]
        # Verify every deflate stream before publishing its offset.
        for off,n in zip(offs,sizes):
            start=int(off);num=int(n)
            if len(zlib.decompress(data[start:start+num]))!=262144:raise ValueError((k,end))
        start=self.file.tell()
        assert self.file.write(data)==len(data)
        self.cnt.ravel()[rr]=sizes
        self.off.ravel()[rr]=offs+start
        return len(data)
    def run(self,jobs):
        last=0;t=time.monotonic();total=0
        for j,job in enumerate(jobs):
            delta=time.monotonic()-last
            if delta<.48:time.sleep(.48-delta)
            last=time.monotonic()
            total+=self.save(job)
            if j<3 or j%50==49 or j==len(jobs)-1:
                self.cnt.flush();self.off.flush()
                stamp(self.kind,j+1,'/',len(jobs),'priority',-job[0],round(total/1e9,3),'GB',round(total/1e6/(time.monotonic()-t),2),'MB/s')
        self.file.close()
def prepare(src):
    gb=country(src,'England').simplify(175,preserve_topology=False).buffer(1000,quad_segs=2)
    pairs=[]
    for f in json.load(open('atlas/uplands.json')):
        pairs.append((LineString(np.array(f['line'])*1000).buffer(2450),1))
    sites=json.load(open('cache/sites/matches.json'))
    pairs+=[(Point(v['bn']).buffer(2900),2)for k,v in sites.items()if v['osm']and not k.startswith('RAF')]
    for f in json.load(open('atlas/belts.json')):
        pairs.append((LineString(np.array(f['line'])*1000).buffer(1000*f['radius']+400),4))
    for k in ['Lasham','Challock','Nympsfield','Long Mynd','Camphill','Sutton Bank','Aston Down','Dunstable']:
        pairs.append((Point(sites[k]['bn']).buffer(4900),5))
    for x,y in [(395.98,82.05),(382.05,80.3),(433,85.6),(449.75,75.35),(597.6,149.2),(467.5,143.45)]:
        pairs.append((Point(x*1000,y*1000).buffer(2000),6))
    return [(p.intersection(gb),n) for p,n in pairs if p.intersects(gb)]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder',type=Path);p.add_argument('area',type=Path)
    p.add_argument('--gap',type=int,default=250000);p.add_argument('--max-gb',type=float,default=26)
    p.add_argument('--estimate',action='store_true');p.add_argument('--extra',type=Path)
    a=p.parse_args()
    a.folder.mkdir(parents=True,exist_ok=True)
    pairs=prepare(a.area)
    if a.extra:
        from shapely.geometry import shape
        pairs.extend((shape(e['geometry']),int(e['properties']['priority']))for e in json.load(open(a.extra))['features'])
    todo=[]
    for kind in ['dtm','dsm']:
        session=requests.Session()
        session.headers['User-Agent']='OpenSkyGB/1.0 (UKCEH COG subsetting for recreational simulation)'
        f=Local(a.folder,kind,session)
        todo.append((f,f.jobs(pairs,a.gap)))
    if a.estimate:return
    if sum(y-x for _,jobs in todo for *_,x,y in jobs)>a.max_gb*1e9:raise ValueError('requested area exceeds transfer allowance')
    with ThreadPoolExecutor(2)as pool:
        futures=[pool.submit(f.run,jobs)for f,jobs in todo]
        for ft in futures:ft.result()
if __name__=='__main__':main()
