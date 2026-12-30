"""Prepare the open-ground fraction and local convexity of the hills.

The two spare alpha planes in the national 10 m seasonal image pair carry
this data, accessed in the exact same grid, with no new texture residency.
The remote fallback still reserves its own alpha for physical water.
"""
from .terrain import SRC,HOME,OLD,full,original,areas,cover,name,write,panes,stamp
from . import landuse
from bake.maps import read
import numpy as np,cv2,struct,json,zlib,time,argparse,hashlib,os
from pathlib import Path
from concurrent.futures import ProcessPoolExecutor,as_completed
from rasterio.features import rasterize
from rasterio.transform import Affine
N=1208
HEAD=struct.Struct('<8siiII')
M=SRC.parent/'pack'
ALL=areas|original
def heights(x,y):
    # Compute local relief from the 10 m surface actually flown by the
    # simulator, including valid LiDAR void fills on the high mountains.
    d=24
    out=np.zeros((1200+2*d+1,)*2,'f4')
    for i,j in panes(x,y):
        if (i,j)not in ALL:continue
        root=OLD/'XC' if (i,j)in original else M/'Atlas'
        slab=np.memmap(root/(name(i,j)+'.dtm'),'<i2',mode='r',shape=(1201,1201))
        u=(i-x)//10+d;v=(j-y)//10+d
        l=max(0,u);b=max(0,v);r=min(len(out),u+1201);t=min(len(out),v+1201)
        out[b:t,l:r]=.1*slab[b-v:t-v,l-u:r-u]
    return .25*(out[:-1,:-1]+out[:-1,1:]+out[1:,1:]+out[1:,:-1])
def sat(x):return np.clip(x,0.,1.)
def ramp(lo,hi,z):
    u=sat((z-lo)/(hi-lo));return u*u*(3.-2.*u)
def relief(x,y):
    sl=np.s_[20:-20,20:-20]
    a=heights(x,y)
    h=a[sl]
    north=sat((y+(np.arange(-4,1204,dtype='f4')[:,None]+.5)*10-478000)/210000)
    dx,dy=[cv2.Sobel(a,-1,i,1-i,ksize=3,scale=.0125) for i in [1,0]]
    g=cv2.magnitude(dx,dy)[sl]
    smooth=lambda v,w:cv2.boxFilter(v,-1,(w,w))
    # Rough scree changes direction over a short distance. A smooth
    # escarpment can be equally steep but still support an intact sward.
    rough=np.sqrt(np.maximum(0.,smooth(dx**2+dy**2,7)-smooth(dx,7)**2-smooth(dy,7)**2))[sl]
    rugged=ramp(.044,.237,rough)
    residual=(a-smooth(a,9))*.42+(a-smooth(a,31))*.073
    curve=np.tanh(residual[sl]/(.66+1.88*g))
    broad=ramp(105.-north*84,353.-north*212,h)
    rising=ramp(.102,.35,g)*ramp(36.-north*32,181.-north*84,h)
    exposed=np.maximum(broad,rising)
    wet=cover(x-40,y-40,N,N,10)
    exposed[(wet==0)|(wet==6)]=0
    texture=np.zeros((N,N,2),'u1')
    texture[:,:,0]=128
    if not np.any(exposed>.007):return texture
    src=landuse.read(x-40,y-40,x+12040,y+12040)
    db,_=read(HOME/'layers',x,y)
    def mask(*classes):
        rings=[p for key in classes for p in (db.get(key,([],))[0] if type(key)==int else src.get(key,()))]
        if not rings:return np.zeros((N,N),'u1')
        return rasterize(rings,out_shape=(N,N),transform=Affine(10,0,x-40,0,10,y-40),
                         all_touched=False,dtype='uint8')
    bare=mask('bare_rock',49)
    openHill=mask('heath','moorland','scrub','wetland','marsh',47,48)
    grass=mask('grass','meadow','farmland','golf',31,32,33)
    protected=mask('airfield','industrial','commercial','residential','woodland','water','orchard',
                   'broadleaf','conifer','mixed_woodland','farmyard','paved','sports','quarry',40,46,70,73)
    q=OLD/'XC' if (x,y)in original else M/'Atlas'
    rgb=cv2.imread(str(q/(name(x,y)+'.jpg')),cv2.IMREAD_COLOR)
    assert rgb is not None and rgb.shape==(N,N,3)
    blue,green,red=rgb[::-1].astype('f4').transpose(2,0,1)
    # Green over red, plus the lack of blue, separates grass and heather
    # from the less saturated rock even in slightly hazy composites.
    living=ramp(.008,.124,(green-red)/(38+green+red))*.46+ramp(.071,.242,(green-blue)/(64+green+blue))*.54
    light=ramp(109,180,.42*red+.47*green+.11*blue)
    summit=ramp(430,952,h)
    grazed=ramp(0,.98,grass.astype('f4')+.17*openHill)
    inclination=np.arctan(g)
    rock=sat(.72*ramp(.43,.99,inclination)+.28*rugged+.11*north+.235*summit+
            .26*light-.39*living-.27*grazed-.08*openHill+.062)
    rock*=np.maximum(ramp(.135,.48,inclination),.88*summit*light)
    rock=np.maximum(rock,bare*.864)
    rock=np.maximum(rock,ramp(.72,1.11,inclination))
    rock=sat(rock)
    areasOnHill=np.maximum(exposed,openHill*ramp(27,135,h)*.75)
    coverage=sat(areasOnHill*(1.-.83*protected)*(1.-.48*grazed*(1.-ramp(.20,.52,inclination))))
    coverage=np.where((wet==0)|(wet==6),0,coverage)
    texture[:,:,0]=np.rint(128+119*curve*coverage)
    texture[:,:,1]=np.rint(coverage*(79+164*rock))
    return texture
def check(path,x,y):
    content=path.read_bytes()
    tag,i,j,size,crc=HEAD.unpack_from(content)
    assert (tag,i,j,size)==(b'OSFELL01',x,y,len(content)-HEAD.size)
    raw=zlib.decompress(content[HEAD.size:])
    assert len(raw)==2*N*N and zlib.crc32(raw)==crc
    return np.frombuffer(raw,'u1').reshape(N,N,2)[::-1]
def build(t,dst,key,verify):
    x,y=t;f=dst/(name(x,y)+'.fell')
    log=SRC/'exposure'/dst.parent.name/(name(x,y)+'.json')
    if not verify and log.is_file() and f.is_file():
        rec=json.loads(log.read_bytes())
        if rec.get('key')==key and f.stat().st_size==rec['size']:return rec
    if not verify:
        a=relief(x,y)
        raw=a[::-1].tobytes()
        compressed=zlib.compress(raw,4)
        write(f,HEAD.pack(b'OSFELL01',x,y,len(compressed),zlib.crc32(raw))+compressed)
    b=check(f,x,y)
    if not verify:assert np.array_equal(a,b)
    m=b[:,:,1]
    out=dict(key=key,size=f.stat().st_size,rough=int((m>=59).sum()),rock=int((m>=164).sum()))
    if not verify:write(log,json.dumps(out).encode())
    return out
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--views',type=Path)
    p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--verify',action='store_true')
    p.add_argument('--dst',type=Path,default=M/'Surface')
    args=p.parse_args();dst=args.dst
    dst.mkdir(exist_ok=True,parents=True)
    (SRC/'exposure'/dst.parent.name).mkdir(exist_ok=True,parents=True)
    key=hashlib.sha256(Path(__file__).read_bytes()).hexdigest()[:16]
    tags=sorted(ALL)
    if args.views:
        tags=set()
        for row in args.views.read_text().splitlines():
            if not row.strip() or row.startswith('#'):continue
            xy=[int(float(v))for v in row.split()[1:3]]
            tags.update(panes(*[a+(b-a)//12000*12000 for a,b in zip([64000,-4200],xy)]))
        tags=sorted(tags&ALL)
    totals=np.zeros(3,'i8');t0=time.monotonic()
    with ProcessPoolExecutor(args.jobs)as pool:
        tasks={pool.submit(build,t,dst,key,args.verify):t for t in tags}
        for i,f in enumerate(as_completed(tasks),1):
            out=f.result();totals+=[out[k]for k in ('size','rough','rock')]
            if i in (2,len(tags)) or i%60==0:
                stamp(i,'/',len(tags),'exposure',round(totals[0]/1e6,1),'MB,',np.round(totals[1:]*1e-4,1),'km²','elapsed',round(time.monotonic()-t0))
if __name__=='__main__':main()

