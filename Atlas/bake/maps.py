"""Join cartography in the national grid. Layers contain no network or pickle dependency."""
from pathlib import Path
import numpy as np,struct,zlib,shapely as sh,collections,math
from scipy.ndimage import map_coordinates,gaussian_filter1d
ORIGIN=np.array([502000,108000])
def original(e,n):
    return e>=460000 and ((e<568000 and 91800<=n<132000) or (e<488800 and 132000<=n<152400))
def read(directory,e,n):
    layers=collections.defaultdict(list); sources=[]
    seen=set()
    for path in sorted(directory.glob(f'*/{e}_{n}.z')):
        key=path.parent.name
        if key.endswith('.new'):continue
        sources.append(key)
        osm=key.startswith('osm_')
        with path.open('rb') as f:
            while size:=f.read(4):
                raw=zlib.decompress(f.read(struct.unpack('<I',size)[0])); pos=0
                while pos<len(raw):
                    ident,k,flags,width,length=struct.unpack_from('<qBBfI',raw,pos);pos+=18
                    if not osm or (k,ident) not in seen:
                        layers[k].append((raw[pos:pos+length],ident,flags,width))
                        if osm:seen.add((k,ident))
                    pos+=length
                assert pos==len(raw)
    for k,v in list(layers.items()):
        b,i,f,w=map(list,zip(*v))
        g=sh.from_wkb(b);i=np.asarray(i);f=np.asarray(f);w=np.asarray(w)
        if 31<=k<=50 or k in (70,71,72,73):
            bad=~sh.is_valid(g)
            if bad.any():g[bad]=sh.buffer(g[bad],0)
            valid=sh.area(g)>.9
        elif k<31 or k>=74:valid=sh.length(g)>.2
        else:valid=~sh.is_empty(g)
        layers[k]=(g[valid],i[valid],f[valid],w[valid])
    return dict(layers),sources
def axes(g):
    with np.errstate(invalid="ignore",divide="ignore"):
        pts=sh.get_coordinates(sh.oriented_envelope(g)).reshape(-1,5,2)
    assert len(g)==len(pts) and np.isfinite(pts).all()
    d=np.diff(pts[:,:3],axis=1);lengths=np.linalg.norm(d,axis=2)
    long=d[np.arange(len(g)),lengths.argmax(axis=1)]
    return .5*(pts[:,0]+pts[:,2]),lengths.max(axis=1),lengths.min(axis=1),np.arctan2(long[:,1],long[:,0])
def vector(directory,X,Y):
    db,inputs=read(directory,X,Y)
    layers=collections.defaultdict(list)
    for k,key in enumerate(('Woodland','Building','Glasshouse','SurfaceWater_Area','SurfaceWater_Line','RailwayTrack'),70):
        if k in db:layers[key].extend(db[k][0])
    for k,key in [(40,'field'),(41,'apron'),(42,'taxiway'),(43,'runway'),(44,'parking'),(45,'solar'),(46,'SurfaceWater_Area')]:
        if k in db:
            g,_,f,_=db[k]
            if k in (42,43):
                layers['mown'].extend(g[(f&64)!=0])
                g=g[(f&64)==0]
            layers[key].extend(g)
    for k,key in [(78,'tide'),(79,'foreshore'),(47,'heath'),(48,'scrub'),(49,'stone'),(27,'cliff')]:
        if k in db:layers[key].extend(db[k][0])
    if 20 in db:layers['hedge'].extend(db[20][0])
    spans=[]
    widths=[0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98,1.54,1.7,1.27,.9,.81,1.13,.78,1.85,3.3,3.2,2.95]
    types=[0,246,246,246,206,206,206,206,155,64,74,74,52,52,52,52,104,246,246,206]
    for k in range(1,27):
        if k not in db or k in (20,23,24):continue
        lines,ids,flags,w=db[k]
        ok=(flags&2)==0
        if k in (21,22):
            soft=ok&((flags&64)!=0)
            widths_m=np.where((w[soft]>2)&(w[soft]<145),w[soft],24 if k==22 else 9)
            layers['mown'].extend(sh.buffer(lines[soft],.5*widths_m,quad_segs=2,cap_style='flat'))
            ok&=~soft
        lines=lines[ok];w=w[ok];ids=ids[ok];flags=flags[ok]
        default=widths[k] if k<20 else {21:6,22:12,25:2.2,26:.7}[k]
        code=types[k] if k<20 else {21:'taxiway',22:'runway',25:'SurfaceWater_Area',26:'SurfaceWater_Line'}[k]
        w=np.where((w>.3)&(w<100),np.clip(.5*w,default*.45,default*3),default)
        layers[code].extend(sh.buffer(lines,w,quad_segs=2,cap_style='flat' if k==22 else 'round'))
        if k<20:
            b=(flags&4)!=0
            layers['bridges'].extend(sh.buffer(lines[b],w[b]+1,quad_segs=2))
            spans.extend(zip([k]*int(b.sum()),lines[b],ids[b]))
    # Use survey roads where the public extract omits small links.
    if 76 in db:
        v,_,_,w=db[76]; layers['osroad'].extend(sh.buffer(v,w,quad_segs=2))
    farms=[]
    # UKFields supplements sparse rural OSM areas. Rank individually mapped
    # plots and precise land-use types above the broad automated segments.
    for t in (33,50,31,32,34,35,37,40):
        if t not in db:continue
        g=db[t][0]
        a=sh.area(g)
        for j in np.flatnonzero((a>210)&(a<8e6)):
            p=g[j]
            typ={33:3,31:1,32:2,34:4,35:1,37:7,40:1,50:3}[t]
            roll=zlib.crc32(p.wkb)%100
            if t in (50,33) and 9500<a[j]<520000 and roll<19:typ=4
            elif t==32 and roll<14:typ=5
            farms.append((p,typ,0 if t==33 and a[j]>400000 else 1 if t==50 else 2))
    farms.sort(key=lambda p:(p[2],-p[0].area))
    layers['farm']=[p for p,k,_ in farms]
    axis=axes(layers['farm'])[3]
    cl=np.array([k*32 for p,k,_ in farms],dtype=int)+np.rint(32*axis/np.pi).astype(int)%32
    directions=(1+np.rint(31*axis/np.pi).astype(int)%31)*8
    if __package__:from .roofplans import plans
    else:from roofplans import plans
    homes=plans(np.array(layers['Building'],object),X,Y,axes)
    return {k:sh.STRtree(v) for k,v in layers.items()},cl,directions,homes,spans,inputs,db
def decks(X,Y,spans,first,terrain):
    x0,y0=X,Y
    origin=ORIGIN
    def sample(p,grid=terrain):
        step=10. if grid is terrain else 5.
        uv=(np.asarray(p)-[x0,y0])/step-(0. if grid is terrain else .5)
        if grid is first:uv+=12.
        return map_coordinates(grid,uv.T[::-1],order=1,mode='nearest')
    width=[0,12.4,11.,9.8,8.45,7.55,7.05,6.76,4.84,3.46,3.4,2.95,2.,1.84,2.61,1.6,3.67,7.3,7.2,6.8]
    def use(t):return 2 if t==16 else int(9<=t<=15)
    def build(t,line):
        mode=use(t);w=width[t]
        def points(u):return sh.get_coordinates(sh.line_interpolate_point(line,u))
        s=np.linspace(0.,line.length,int(np.ceil(line.length/3.5))+1)
        xy=points(s)
        left,right=xy[0],xy[-1]
        f0,f1=xy[1]-left,right-xy[-2]
        f0/=np.linalg.norm(f0);f1/=np.linalg.norm(f1)
        approaches=sample([left-f0*d for d in (3.,7.,12.)]+[right+f1*d for d in (3.,7.,12.)])
        # Trim the estimate from either bank. The central ground can be the
        # river bed or a depressed road, while a tree or train may top the scan.
        a,b=np.median(approaches[:3]),np.median(approaches[3:])
        limit=.046 if mode==2 else .117 if mode==1 else .081
        slope=np.clip((b-a)/(line.length+13.),-limit,limit)
        z0=(a+b)*.5+(s-line.length*.5)*slope
        g=sample(xy)
        normal=np.gradient(xy,axis=0)[:,::-1]*[-1.,1.]
        normal/=np.maximum(.01,np.linalg.norm(normal,axis=1)[:,None])
        scanned=np.array([sample(xy+normal*d,first) for d in (-.28*w,0.,.28*w)])
        below=np.quantile(scanned,.29,axis=0)
        # Favour returns tracking the chord through the cut. Require a
        # contiguous plateau before introducing additional clearance.
        relative=below-z0
        good=np.isfinite(relative)&(relative>-.9)&(relative<max(1.7,min(6.,line.length*.074)))
        observed=np.clip(np.median(relative[good]),0.,3.25) if good.sum()>=max(3,len(s)*.50) else 0.
        if mode==1:observed=min(observed,.65)
        lift=np.clip(.29+.65*observed,.26,2.2)
        z=z0+lift+(.08 if mode==2 else min(.28,line.length*.008))*np.sin(np.pi*s/line.length)
        # At grazing angles keep the road skin clear of the 10 m triangular
        # terrain. Propagate minimum heights along the span at a bounded grade.
        z=np.maximum(z,g+.24)
        if len(z)>3:z=np.maximum(z,gaussian_filter1d(z,1.38))
        for d in (1,-1):
            h=z[::d]
            for j in range(1,len(h)):h[j]=max(h[j],h[j-1]-limit*(s[1]-s[0]))
        ends=sample([left-f0*20.,right+f1*20.])
        if max(z[0]-ends[0],z[-1]-ends[1])>12. or np.min(np.linalg.norm(np.diff(xy,axis=0),axis=1))<.2:return
        # Infer access structure and material only. Individual bridge designs
        # and clearances are unknown.
        detail=0 if mode!=1 or line.length<16. else 9
        packed=np.column_stack((xy-origin,z)).astype('<f4')
        return mode,detail,w,packed,g
    data=[]
    for t,ln,ident in spans:
        if not 1.4<=ln.length<470:continue
        (x,y),(_,_) = ln.coords[0],ln.coords[-1]
        x,y=(np.array(ln.coords[0])+ln.coords[-1])*.5
        if not (X<=x<X+12000 and Y<=y<Y+12000) or original(x,y):continue
        item=build(t,ln)
        if not item:continue
        mode,detail,w,p,g=item
        if np.isfinite(p).all():data.append(struct.pack('<IBBHf',zlib.crc32(struct.pack('<Q',ident)),detail,mode,len(p),w)+p.tobytes())
    return struct.pack('<8sI',b'SDDECK01',len(data))+b''.join(data)
