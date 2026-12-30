"""Private build-side line of sight review. No chart or track data goes into scenery.
Use with the current data read by the same loader as the native simulator.
All grids stay in the cache. The release carries only finished scenery.
"""
import cv2,os,json,sys,hashlib,time
from pathlib import Path
import numpy as np
from scipy.ndimage import gaussian_filter,distance_transform_edt
from rasterio.features import rasterize
from rasterio.transform import Affine
from shapely.geometry import Polygon,Point,LineString
from .terrain import SRC,HOME
D=Path(os.environ["XC_ORIGINAL"])
folder=SRC/'priority'
x0=64000;y0=-4200
NX=1080;NY=1700
def pathmap(polys,m=1):
    return rasterize(polys,out_shape=(NY//m,NX//m),transform=Affine(600*m,0,x0,0,600*m,y0),dtype='uint8',all_touched=True)
def ground():
    # 50 m OS survey, sample worst nearby obstruction in each 1.2km cell
    h=np.memmap(D/'Britain/Ground.bin',dtype='<i2',mode='r',shape=(20000,14000))
    a=np.zeros((850,540),np.float32);b=a.copy()
    for j in range(4,836,8):
        i=(j*1200+y0)//50
        z=h[i:i+8*24,1280:1280+530*24].reshape(8,24,530,24)
        a[j:j+8,:530]=z.mean((1,3))*.1
        b[j:j+8,:530]=z.max((1,3))*.1
    return a,b

def zones(file):
    result=[]
    for row in Path(file).read_text().splitlines():
        n,k,c,lo,hi,a,b,g,coords=row.split('\t')
        p=Polygon(np.fromstring(coords.replace(',',' '),sep=' ',dtype='d').reshape(-1,2))
        if not p.is_valid or p.area<1:raise ValueError('Invalid national chart polygon')
        if int(lo)*.3048<3100:
            result.append((p,int(lo)*.3048,int(hi)*.3048,int(g),int(a),int(b),k))
    assert len(result)>450
    return result
def vista(volumes,strict=False):
    h,high=ground()
    out=np.zeros((2,850,540),np.float32)
    off=np.indices((850,540))
    for agl,km,weight in [(150,7,.24),(500,19,.32),(1050,35,.31),(1600,43,.13)]:
        z=h+agl
        open_at=np.ones_like(h)
        for p,lo,hi,g,agl0,agl1,kind in volumes:
            if not strict and g>=2:continue
            l,d,r,u=p.bounds
            x=max(0,int((l-x0)/1200));y=max(0,int((d-y0)/1200));X=min(540,int((r-x0)/1200)+1);Y=min(850,int((u-y0)/1200)+1)
            if X<=x or Y<=y:continue
            mask=rasterize([p],out_shape=(Y-y,X-x),transform=Affine(1200,0,x0+x*1200,0,1200,y0+y*1200),dtype='uint8').astype(bool)
            alt=z[y:Y,x:X]
            base=h[y:Y,x:X]
            mask&=(alt>=lo+agl0*base)&(alt<hi+agl1*base)
            q=open_at[y:Y,x:X]
            q[mask]=np.minimum(q[mask],.45 if kind=='Danger' and not strict else 0.)
        near=(distance_transform_edt(h<=0)<7)
        open_at*=near
        out[0]+=open_at*weight
        seen=np.zeros_like(h);potential=0.
        for theta in np.linspace(0,2*np.pi,28,endpoint=False):
            horizon=np.full_like(h,-10000)
            for k in range(1,int(km*1000/1200)+1):
                dx,dy=round(k*np.sin(theta)),round(k*np.cos(theta));d=1200*np.hypot(dx,dy)
                source=np.s_[max(0,-dy):850-max(0,dy),max(0,-dx):540-max(0,dx)]
                target=np.s_[max(0,dy):850-max(0,-dy),max(0,dx):540-max(0,-dx)]
                cur=(high[target]-z[source]-np.float32(d*d/12742000))/np.float32(d)
                factor=np.float32(1/np.sqrt(k));potential+=factor
                top=horizon[source]
                seen[target]+=factor*open_at[source]*(cur>top-.002)
                np.maximum(top,cur,out=top)
        out[1]+=weight*seen/potential
        print('views',agl,km,'conservative' if strict else 'comparison',time.ctime(),flush=True)
    broad=np.stack([cv2.resize(gaussian_filter(q,2),(NX,NY),interpolation=cv2.INTER_LINEAR)for q in out])
    return broad
def priority(v):
    n=np.load(folder/'density.npz')['n']
    grid=np.indices((NY,NX),dtype='f4')
    grid[0]=grid[0]*.6-.2;grid[1]=grid[1]*.6+63.8
    def lift(a):
        return cv2.remap(a.astype('f4'),grid[1],grid[0],cv2.INTER_LINEAR)
    las,oth=lift(n[1]),lift(n[0])
    flow=las+1.2*oth
    heat=np.clip(np.log1p(cv2.GaussianBlur(flow,(0,0),1.5))/np.log(28),0,1)
    ridge=json.loads((HOME/'atlas/belts.json').read_bytes())
    center=pathmap([LineString(np.array(line['line'])*1000) for line in ridge])
    span=pathmap([LineString(np.array(line['line'])*1000).buffer(line['radius']*1000)for line in ridge])
    sites=json.loads((SRC/'sites/matches.json').read_bytes())
    ground_sites=[Point(v['bn']) for k,v in sites.items() if v['osm'] and not k.startswith('RAF')]
    ring=pathmap(ground_sites)
    near=distance_transform_edt(1-ring)*.6
    edge=distance_transform_edt(1-center)*.6
    on=np.exp(-edge*.21);club=np.exp(-near*.13)
    strength=np.maximum(heat*.94,club*.64)
    # Visibility is graded over broad neighbourhoods, no chart geometries exported.
    high=np.clip(.28*v[0]+.32*np.minimum(1,v[1]*2)+.18*strength+.18*club+.2*on,0,1)
    low=(.21*v[0]+.07*v[1]+.59*heat+.31*club+.42*on)
    low=np.clip(np.maximum.reduce([low,.87*(near<4.5),.96*span,.67*(edge<6)]),0,1)
    full=np.zeros((85,54),bool)
    for x,y in json.loads((HOME/'atlas/bake.json').read_bytes())+json.loads((HOME/'extent.json').read_bytes()):full[(y-y0)//12000,(x-x0)//12000]=1
    mask=full.repeat(20,0).repeat(20,1)

    return dict(low=low.astype('f4')*mask,high=high.astype('f4')*mask)

def run(archive):
    from . import current_vista as current
    from .terrain import write
    import io
    out=SRC/'metrics/sightline'
    out.mkdir(parents=True,exist_ok=True)
    with current.verified(archive) as (file,info):
        volumes=zones(file)
        outputs={}
        for key,strict in [('baseline',False),('cautious',True)]:
            result=vista(volumes,strict)
            choices=priority(result)
            buffer=io.BytesIO()
            np.savez_compressed(buffer,vista=result,**choices)
            contents=buffer.getvalue()
            info[key]=hashlib.sha256(contents).hexdigest()
            old=out/(key+'.npz')
            if old.is_file():
                with np.load(old)as f:
                    print(key,'maximum change from previous visibility review',
                          {k:float(np.max(np.abs(f[k]-v)))for k,v in dict(vista=result,**choices).items()})
            outputs[old]=contents
    for dest,contents in outputs.items():write(dest,contents)
    write(out/'cycle.json',json.dumps(info).encode())
    current.check(out)
    print('Verified sightlines from UK AIP effective',info['edition'])

if __name__=='__main__':run(sys.argv[1])
