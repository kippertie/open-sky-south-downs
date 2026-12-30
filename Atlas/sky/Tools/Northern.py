"""Bake the Lasham arm into a sidecar with the original Reach and Swards page formats.
Run after AtlasRoutes.py and LashamSurvey.py, with OS OpenMap Local SU and
Sentinel-2 TCI (30UXB, 20 May and 29 July 2024) in the survey folder. All rasters use
OSGB 1936 British National Grid. Inputs remain unmodified.
"""
from pathlib import Path
import sys,struct,pickle,json,zlib,collections,math
import numpy as np, cv2, shapely as sh, pyogrio.raw as ogr, rasterio as rio
from rasterio.features import rasterize
from rasterio.warp import reproject,Resampling
from rasterio.transform import Affine
from PIL import Image,ImageFilter
root,out,base=map(Path,sys.argv[1:4]);out.mkdir(exist_ok=True,parents=True)
W,H=28800,20400;X,Y=460000,132000
cv2.setNumThreads(1)
def read(kind):
    v=np.empty((H//5,W//5),'f4')
    for y in range(4):
        for x in range(4):
            with Image.open(root/f'lidar/{kind}-{X+7200*x}-{Y+5100*y}.tif') as im:
                v[1020*y:1020*(y+1),1440*x:1440*(x+1)]=np.asarray(im)[::-1]
    invalid=(v<0)|(v>400)|~np.isfinite(v)
    print(kind,v.min(),v.max(),invalid.sum(),flush=True)
    if invalid.any():
        if invalid.sum()>50000:raise ValueError('Check EA coverage')
        v[invalid]=0
        v=cv2.inpaint(v,invalid.astype('u1'),5,cv2.INPAINT_NS)
    return v
ground=read('dtm')
tops=read('first');tops-=ground
# Heights are node centred while the first return and bare-earth grids are cell centred.
z=cv2.blur(np.pad(ground,((0,1),(0,1)),mode='edge'),(2,2),borderType=cv2.BORDER_REPLICATE)[::2,::2].copy()
del ground
south=np.fromfile(base/'Range.bin',offset=32,dtype='<i2').reshape(10,27,201,201)[9,:8,-1,:200].flatten()
seam=np.interp(np.arange(len(z[0]))*.5,np.arange(len(south)),south)*.1
print('Seam difference m',np.percentile(np.abs(z[0]-seam),[50,95,100]),flush=True)
# Fade the measured discrepancy, preserving real slopes even in the first rows.
z[:7]+=(seam-z[0])[None,:]*np.linspace(1,0,7)[:,None]
z=np.rint(z*10).astype('<i2')
with open(out/'LashamHeight.bin','wb') as fp:
    fp.write(struct.pack('<8s5i',b'SDNORTH1',X,Y,10,z.shape[1],z.shape[0]));fp.write(z.tobytes())
with rio.open(root/'s2024.tif') as d:
    rgb=np.zeros((3,H//10,W//10),'u1')
    reproject(rio.band(d,[1,2,3]),rgb,dst_crs='EPSG:27700',dst_transform=Affine(10,0,X,0,-10,Y+H),resampling=Resampling.bilinear)
    print('TCI coverage',np.mean(np.max(rgb,axis=0)>0),flush=True)
    assert np.mean(np.max(rgb,axis=0)>0)>.999
# Replace July clouds and their ground shadows using a second observation
# on the same orbital track, checked against its own L2A classification.
def scl(path):
    with rio.open(root/path) as d:
        a=np.zeros((H//10,W//10),'u1')
        reproject(rio.band(d,1),a,dst_crs='EPSG:27700',dst_transform=Affine(10,0,X,0,-10,Y+H),resampling=Resampling.nearest)
        return np.isin(a,[0,3,8,9,10])
bad=scl('class24.tif')
badAlt=scl('S2B_30UXB_20240520_0_L2A.tif')
assert not np.any(bad&badAlt)
with rio.open(root/'may2024.tif') as d:
    clear=np.empty_like(rgb)
    reproject(rio.band(d,[1,2,3]),clear,dst_crs='EPSG:27700',dst_transform=Affine(10,0,X,0,-10,Y+H),resampling=Resampling.bilinear)
# Calibrate overlapping clear pixels, then only fill masked observations.
mix=cv2.GaussianBlur(cv2.dilate(bad.astype('f4'),np.ones((15,15),'u1')),(15,15),2.6)*(~badAlt)
idx=~(bad|badAlt)
quantiles=[1,8,24,50,72,90,98,99.9]
for k in range(3):
    a,b=[np.percentile(rgb0[k][idx][::5],quantiles) for rgb0 in (clear,rgb)]
    lut=np.interp(range(256),[0,*a,255],[0,*b,255])
    rgb[k]=np.rint(rgb[k]*(1.-mix)+lut[clear[k]]*mix).astype('u1')
del clear
levels=[0,30,50,65,80,100,125,160,205,255]
curves=[[18,54,87,111,132,155,175,196,218,235],[16,44,72,97,122,151,173,194,219,239],[17,49,73,90,102,121,145,171,203,226]]
lut=[round(x) for curve in curves for x in np.interp(range(256),levels,curve)]
wide=np.array(Image.fromarray(rgb.transpose(1,2,0)).point(lut).filter(ImageFilter.UnsharpMask(radius=1.7,percent=50,threshold=3)))[::-1].copy()
del rgb
bbox=(X-110,Y-110,X+W+110,Y+H+110)
def osmap(name):
    return sh.from_wkb(ogr.read(root/f'os/SU_{name}.shp',bbox=bbox,columns=[])[2])
layers=collections.defaultdict(list)
for src in ('Woodland','Building','Glasshouse','SurfaceWater_Area','SurfaceWater_Line','RailwayTrack'):
    layers[src]=list(osmap(src))
    print(src,len(layers[src]),flush=True)
farms=[];taxi=collections.defaultdict(list)
widths=[0,5.9,4.95,4.3,3.55,3.15,2.82,2.95,1.98,1.54,1.7,1.27,.9,.81,1.13,.78,1.85,3.3,3.2,2.95]
types=[0,246,246,246,206,206,206,206,155,64,74,74,52,52,52,52,104,246,246,206]
for path in sorted(root.glob('*.routes')):
    ways,fields,parts=pickle.load(open(path,'rb'))
    for t,flags,p in ways:
        if np.min(p[:,1])>bbox[3] or np.max(p[:,0])<bbox[0]:continue
        if np.max(p[:,1])<bbox[1] or np.min(p[:,0])>bbox[2]:continue
        a=sh.LineString(p)
        if a.length<.01:continue
        taxi[t].append(a)
        if flags&4:layers['bridges'].append(a.buffer(widths[t]+1,quad_segs=2))
    for typ,p in parts:layers[typ].append(p)
    for typ,p in fields:
        k=dict(grass=1,pitch=1,park=1,golf_course=1,meadow=2,farmland=3,orchard=7,allotments=4).get(typ,0)
        if not k or p.area<210 or p.area>8e6:continue
        roll=zlib.crc32(p.wkb)%100
        if 9500<p.area<520000:
            if k==3 and roll<19:k=4
            elif k==2 and roll<14:k=5
        farms.append((p,k))
    del ways,fields,parts
for t,lines in taxi.items():
    layers[types[t]].extend(sh.buffer(lines,widths[t],quad_segs=2))
del taxi
for id,t,ref,name,surface,w,pts in json.loads((root/'hampshire.air.json').read_text()):
    if -35700<pts[0][0]<-32900 and 34300<pts[0][1]<36900:
        pts=np.array(pts)+[502000,108000]
        if t=='aerodrome':
            air=sh.Polygon(pts).buffer(0)
            layers['field'].append(air)
            farms.append((air,1))
        if t=='taxiway' and len(pts)>1:
            layers['taxiway'].append(sh.LineString(pts).buffer(4.1 if name=='Perimeter Road' else 7,quad_segs=3))
def axes(g):
    pts=sh.get_coordinates(sh.oriented_envelope(g)).reshape(-1,5,2)
    d=np.diff(pts[:,:3],axis=1);lengths=np.linalg.norm(d,axis=2)
    long=d[np.arange(len(g)),lengths.argmax(axis=1)]
    return .5*(pts[:,0]+pts[:,2]),lengths.max(axis=1),lengths.min(axis=1),np.arctan2(long[:,1],long[:,0])
farms.sort(key=lambda p:-p[0].area)
layers['farm']=[p for p,k in farms]
axis=axes(layers['farm'])[3]
cl=np.array([k*32 for p,k in farms])+np.rint(32*axis/np.pi).astype(int)%32
directions=(1+np.rint(31*axis/np.pi).astype(int)%31)*8
print('Parcels',len(farms),'hectares',round(sum(a.area for a,k in farms)/1e4),flush=True)
bld=np.array(layers['Building'],object)
bld=bld[sh.area(bld)>27.]
xy,L,B,a=axes(bld)
scale=np.clip(np.sqrt(sh.area(bld)/np.maximum(.01,L*B)),.68,.985);L*=scale;B*=scale
points=sh.points(xy)
density=np.bincount(sh.STRtree(points).query(points,predicate='dwithin',distance=47)[0],minlength=len(xy))
use=np.where((L*B>420)&(B>10),np.where(density>6,3,1),0)
use[(use==0)&(L>25)&(B<14)]=7
homes=collections.defaultdict(bytearray)
hangars=[]
for j,(x,y) in enumerate(xy):
    if not (X<=x<X+W and Y<=y<Y+H and B[j]>=2.6):continue
    if -35500<x-502000<-33000 and 34700<y-108000<36600 and (air.buffer(40).contains(points[j]) or math.hypot(x-467300,y-143950)<570) and B[j]*L[j]>82:
        cols,rows=np.clip(((x-X)/5,(y-Y)/5),1,[W//5-2,H//5-2]).astype(int)
        h=np.clip(np.percentile(tops[rows-1:rows+2,cols-1:cols+2],75),3,32)
        hangars.append([x-502000,y-108000,L[j],B[j],a[j],h])
        continue
    if L[j]>209 or B[j]>98:continue
    i=int((x-X)//600)+48*int((y-Y)//600)
    homes[i].extend(struct.pack('<HHhHHB',round((x-X)%600*100),round((y-Y)%600*100),round(a[j]*1e4),round(L[j]*100),round(B[j]*100),int(use[j])))
print('Structures',sum(map(len,homes.values()))//11,'Airfield',len(hangars),flush=True)
np.savetxt(root/'Hangars.tsv',np.asarray(hangars),fmt='%.4f')
trees={k:sh.STRtree(v) for k,v in layers.items()};del layers
# 60 metres of overlap for all edge kernels, including shore and field distance.
P=60;S=2400;D=S+P*2;pack={}
def process(x,y):
    ax,ay=X+x-P,Y+y-P
    region=sh.box(ax,ay,ax+D,ay+D)
    def get(name):
        tree=trees[name]
        ids=np.sort(tree.query(region))
        return ids,tree.geometries[ids]
    def make(polys,m,values=None,dtype='u1'):
        shape=(D//m,D//m)
        if not len(polys):return np.zeros(shape,dtype)
        return rasterize(polys if values is None else zip(polys,values),out_shape=shape,transform=Affine(m,0,ax,0,m,ay),default_value=1,dtype=np.dtype(dtype).name)
    def layer(k,m,w=0):
        if k not in trees:return make([],m)
        ids,q=get(k)
        return make(sh.buffer(q,w,quad_segs=2) if w else q,m)
    def resize(img,m,how=cv2.INTER_LINEAR):return cv2.resize(img,(D//m,D//m),interpolation=how)
    def shrink(img,m):return resize(img,m,cv2.INTER_AREA)
    def source(img,m):
        i=np.clip(np.arange((x-P)//m,(x+S+P)//m),0,W//m-1)
        j=np.clip(np.arange((y-P)//m,(y+S+P)//m),0,H//m-1)
        return img[np.ix_(j,i)]
    water=layer('SurfaceWater_Area',2)
    drain=layer('SurfaceWater_Line',2)
    def dist(mask):return cv2.distanceTransform(mask,cv2.DIST_L2,5)
    gap=np.clip(dist(1-water)-dist(water),-15,15)
    bank=np.clip(np.rint(128+8*cv2.GaussianBlur(gap,(7,7),.94)),8,248).astype('u1')
    bank[(drain>0)&(gap>2)]=108
    asphalt=layer('parking',1)
    paths=np.zeros_like(asphalt)
    for k in (52,74,64,'parking',155,206,246,104,'RailwayTrack','apron','taxiway','runway'):
        m=layer(k,1,1.52 if k=='RailwayTrack' else 0)
        paths[m!=0]={'parking':138,'RailwayTrack':104,'apron':210,'taxiway':210,'runway':225}.get(k,k)
    roads=shrink(paths,2)
    decks=layer('bridges',2)
    roads[(water!=0)&(decks==0)]=0
    built=layer('Building',5)|layer('Glasshouse',5)
    woodland=layer('Woodland',5)
    hedge=layer('hedge',5,1.65)
    canopy=source(tops,5).clip(0,31.5)
    h=canopy.copy()
    h[(woodland!=0)&(h<2)&(cv2.blur(h,(5,5))>5.4)]=3.
    h[hedge!=0]=np.maximum(h[hedge!=0],2.12)
    # Ignore transient aircraft returns on the grass, keep the measured perimeter woods.
    mask=layer('field',5)
    h[(h<1.48)|(built!=0)|(shrink(paths,5)>66)|(resize(water,5)>0)|(resize(decks,5)>0)|((mask!=0)&(woodland==0)&(h<8.5))]=0
    c=np.minimum(63,np.rint(h*2)).astype('u1')
    ii,lots=get('parking');lots=lots[sh.area(lots)>85]
    if len(lots):
        codes=64+np.rint(64*axes(lots)[3]/np.pi).astype(int)%64
        align=make(lots,5,codes)
        park=(align>0)&(shrink(asphalt.astype('f4'),5)>.94)&(built==0)&(c==0)
        c[park]=align[park]
    c[built!=0]=128+np.maximum(12,np.rint(canopy[built!=0]*2)).astype('u1')
    ii,plots=get('farm')
    ids=make(plots,2,np.arange(1,len(ii)+1),'u2')
    code=np.r_[0,cl[ii]].astype('u1')[ids]
    kind=np.r_[0,directions[ii]].astype('u1')[ids]
    kind[(bank<197)|(roads!=0)]=0
    kind[(drain>0)&(water==0)]=3
    kind[decks!=0]=4
    inside=(cv2.dilate(ids,None)==cv2.erode(ids,None))&(ids>0)
    edge=np.where(code>0,np.minimum(31,1+np.rint(2*dist(inside.astype('u1')))),0).astype('u1')
    photo=source(wide,10).astype('f4')
    def tint(rgb,u):
        a=u[:,:,None]
        photo[:]=photo*(1-a)+np.array(rgb,'f4')*a
    top=np.minimum(np.where((c&64)!=0,0,c&63),45).astype('f4')
    shade=np.clip(resize(np.roll(cv2.GaussianBlur(top,(5,5),1.25),(1,-1),(0,1)),10)/31,0,1)
    photo*=1-.17*shade[:,:,None]
    tint([52,74,43],.44*shrink(((c>0)&(c<64)).astype('f4'),10))
    residential=cv2.GaussianBlur(shrink(built.astype('f4'),10),(9,9),2)
    tint([120,113,105],np.clip((residential-.16)*2,0,.72))
    tint([121,110,99],.52*shrink(built.astype('f4'),10))
    tint([126,126,118],.91*shrink(np.minimum(1.,paths.astype('f4')/170),10))
    tint([112,109,101],.85*shrink(asphalt.astype('f4'),10))
    tint([69,95,96],.8*shrink(water.astype('f4'),10))
    tint([87,96,78],.35*shrink(drain.astype('f4'),10))
    for j in range(4):
        for i in range(4):
            u=x+i*600;v=y+j*600
            if u>=W or v>=H:continue
            idx=v//600*48+u//600
            def crop(img,m,n,p=0):
                s=(P+i*600)//m-p;t=(P+j*600)//m-p
                return img[t:t+n,s:s+n]
            alt=z[v//10:v//10+61,u//10:u//10+61].copy()
            alt[:,1:]=np.diff(alt,axis=1)
            wet=crop(bank,2,308,4)
            raw=wet.tobytes()+crop(roads,2,308,4).tobytes()+crop(kind,2,308,4).tobytes()+crop(c,5,124,2).tobytes()+alt.tobytes()+homes[idx]
            field=crop(code,2,308,4)
            turf=zlib.compress(field.tobytes()+crop(edge,2,308,4).tobytes(),5) if field.any() else b''
            pack[idx]=(zlib.compress(raw,4),len(raw),int(np.any(wet<128)),turf)
            wide[v//10:v//10+60,u//10:u//10+60]=np.clip(crop(photo,10,60),0,255)
for y in range(0,H,S):
    for x in range(0,W,S):process(x,y)
    print(y,len(pack),flush=True)
assert len(pack)==48*34
with open(out/'LashamTiles.bin','wb') as f:
    f.write(struct.pack('<8sII',b'SDARM001',48,34))
    for i in range(len(pack)):
        data,n,wet,turf=pack[i];f.write(struct.pack('<4I',len(data),n,wet,len(turf)));f.write(data);f.write(turf)
    print('Tiles',f.tell(),flush=True)
Image.fromarray(wide[::-1]).save(out/'Lasham.jpg',quality=94,subsampling=0,comment=b'Contains modified Copernicus Sentinel data 2024. Contains OS data Crown copyright 2026. OSM contributors ODbL 1.0.')
