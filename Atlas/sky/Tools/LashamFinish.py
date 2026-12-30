"""Post-process Northern.py with a second seasonal crop and a 2 m lightness layer.

Usage: LashamFinish.py survey original-arm-directory new-assets-directory
Original arm is always read-only. Measurements are OSGB 1936 / EPSG:27700.
Uses Sentinel-2 L2A 20 May + 29 July 2024, mapped field boundaries and EA
first returns from Northern.py. Rows, soil stress, verge and traffic traces
are synthetic. No higher ground survey accuracy is implied.
"""
import sys,struct,zlib
from pathlib import Path
import numpy as np,cv2,rasterio as rio
from PIL import Image
from rasterio.warp import reproject,Resampling
from rasterio.transform import Affine

survey,src,dst=map(Path,sys.argv[1:4])
assert src.resolve()!=dst.resolve()
dst.mkdir(exist_ok=True,parents=True)
cv2.setNumThreads(1)
def sat(k):return np.clip(k,0.,1.)
def ramp(x,lo,hi):
    t=sat((x-lo)/(hi-lo))
    return t*t*(3.-2.*t)
def luma(a):return a[:,:,0]*.29+a[:,:,1]*.58+a[:,:,2]*.13
def blur(a,v):return cv2.GaussianBlur(a,(0,0),v)
def stretch(a,w,h):return cv2.resize(a,(w,h),interpolation=cv2.INTER_CUBIC)
def tci(image):
    with rio.open(survey/(image+'.tif')) as d:
        data=np.zeros((d.count,2040,2880),'u1')
        reproject(rio.band(d,list(range(1,d.count+1))),data,dst_crs='EPSG:27700',
            dst_transform=Affine(10,0,460000,0,-10,152400),
            resampling=Resampling.bilinear if d.count==3 else Resampling.nearest)
        return data.transpose(1,2,0)[::-1].copy()
summer=np.array(Image.open(src/'Lasham.jpg'))[::-1].copy()
may=tci('may2024')
hazard=np.isin(tci('S2B_30UXB_20240520_0_L2A')[:,:,0],[0,1,3,8,9,10])
assert np.mean(hazard)<.08
coverage=1.-blur(cv2.dilate(np.float32(hazard),np.ones((11,11),'u1')),3.)
# Register the field change to the same ground. Suppress the short-lived
# effects of crop growth on the airfield, roads, buildings and woods.
parcels=np.zeros((2040,2880),'u1')
field=np.zeros_like(parcels)
startX,startY=1,7
tiles=24
n=tiles*300
side=n+8
tag=np.zeros((side,side),'u1')
dist=np.zeros_like(tag)
canopy=np.zeros((120*tiles+4,120*tiles+4),'u1')
with (src/'LashamTiles.bin').open('rb') as f:
    assert struct.unpack('<8sII',f.read(16))==(b'SDARM001',48,34)
    for j in range(34):
        for i in range(48):
            size,raw,wet,fields=struct.unpack('<4I',f.read(16))
            data=zlib.decompress(f.read(size))
            assert len(data)==raw
            mask=np.frombuffer(data,dtype='u1',count=308*308*3).reshape(3,308,308)
            c=np.frombuffer(data,dtype='u1',offset=308*308*3,count=124**2).reshape(124,124)
            if fields:
                code,rim=np.frombuffer(zlib.decompress(f.read(fields)),dtype='u1').reshape(2,308,308)
            else:code=rim=np.zeros((308,308),'u1')
            y0=j*60;x0=i*60
            sl=np.s_[y0:y0+60,x0:x0+60]
            parcels[sl]=code[6:-2:5,6:-2:5]>>5
            clear=(mask[0]>146)&(mask[1]<25)&(code>=64)
            field[sl]=np.uint8(np.rint(255.*clear[4:-4,4:-4].reshape(60,5,60,5).mean(axis=(1,3))))
            u=i-startX;v=j-startY
            if 0<=u<tiles and 0<=v<tiles:
                sl=np.s_[v*300:v*300+308,u*300:u*300+308]
                tag[sl]=code
                dist[sl]=rim
                canopy[v*120:v*120+124,u*120:u*120+124]=np.where(c>=64,0,c)
    assert f.read()==b''
# Soft edge on the 10 m material. Keep the metre-scale boundary for
# close detail. A different curve is used for the spring observation.
roi=np.s_[650:1630,100:1460] # -41000 / 30500 to -27400 / 40300
levels=[0,15,30,50,65,80,100,125,160,205,255]
curves=[[20,42,63,87,109,128,147,166,187,206,221],
        [22,48,77,99,116,132,148,166,189,211,229],
        [21,39,57,71,88,101,117,137,162,186,213]]
spring=np.stack([np.interp(may[roi][:,:,k],levels,c) for k,c in enumerate(curves)],axis=2).astype('f4')
s=summer[roi].astype('f4')
# Dilate the support by just over one 10 m pixel. Otherwise mixing
# the July ground into the May image creates a straw halo around the
# darker growing crops. Re-mask mapped woodland and metalled surfaces.
foot=field[roi].astype('f4')/255.
dilated=cv2.dilate(foot,cv2.getStructuringElement(cv2.MORPH_ELLIPSE,(5,5)))
hedge=ramp(s[:,:,1],58.,86.)
paving=1.-ramp((s.max(axis=2)-s.min(axis=2)),7.,21.)
w=coverage[roi]*blur(dilated,.63)*hedge*(1.-paving*.9)
# De-emphasise light, very red chalk and clipped yellow spots in both
# observations. Retain local gradients in healthy and sparse crops.
def grade(r):
    lum=luma(r)
    neutral=np.dstack([lum*.977,lum*1.01,lum*.91])
    a=.138+.23*ramp(r[:,:,0]-r[:,:,1],8,62)+.096*ramp(r[:,:,1]-r[:,:,0],16,58)
    value=r*(1-a[:,:,None])+neutral*a[:,:,None]
    value-=(.24*np.maximum(0.,lum-155.))[:,:,None]
    return value
spring=grade(spring)
spring+=np.clip((luma(spring)-blur(luma(spring),2.2))*1.01,-17,17)[:,:,None]
base=grade(s)
yy,xx=np.mgrid[:980,:1360]
w*=ramp(np.minimum(np.minimum(xx,1359-xx),np.minimum(yy,979-yy)),0,66)
w=w.astype('f4')[:,:,None]
middle=s+w*(base-s)
s=s+w*(spring-s)
comment=b'Contains modified Copernicus Sentinel data 2024. Contains OS data Crown copyright 2026. OSM contributors ODbL 1.0.'
def save(data,name):
    Image.fromarray(np.uint8(np.clip(data[::-1],0,255))).save(dst/name,quality=96,subsampling=0,comment=comment)
save(s,'LashamSpring.jpg')
summer[roi]=np.uint8(np.clip(middle,0,255))
save(summer,'Lasham.jpg')
print('Seasonal cover (km^2)',w.sum()*.0001,flush=True)
if '--colour' in sys.argv:sys.exit(0)
del w,base,s,spring,yy,xx,middle,hazard,coverage,parcels,field
# Use the *whole parcel* before cutting tiles. Label connected interiors
# once so that the headlands, drill direction and tonal balance cannot
# change at a 600 m page boundary. Crop the outer 270 m to neutral.
count,ids=cv2.connectedComponents(np.uint8((dist>1)&(tag>=32)),connectivity=4)
rng=np.random.default_rng(5451034)
seed=rng.uniform(-1,1,count).astype('f4');seed[0]=0.
print('Interior regions',count-1,flush=True)
def noise(step):
    # Analytic seed at world-grid knots. Sample independently in blocks
    # with at least two common neighbours for the cubic interpolation.
    return rng.standard_normal((side//step+5,side//step+5),dtype='f4')
grids=[(k,noise(k)) for k in (78,24,11,4,2)]
rawChange=luma(may.astype('f4'))
season=(rawChange-blur(rawChange,1.65))*.74
season+=.52*(luma(summer)-blur(luma(summer),2.11))
season=np.clip(season,-19.,19.).astype('f4')
del may,rawChange,summer
tone=np.zeros_like(tag)
def makeBlock(a,b,w,h):
    sx=np.arange(a,a+w,dtype='f4')[None,:]
    sy=np.arange(b,b+h,dtype='f4')[:,None]
    x=-42000.+600.*startX+sx*2.-7.
    y=24000.+600.*startY+sy*2.-7.
    sl=np.s_[b:b+h,a:a+w]
    def sample(image,u,v):
        return cv2.remap(image,np.broadcast_to(u,(h,w)),np.broadcast_to(v,(h,w)),cv2.INTER_CUBIC,
            borderMode=cv2.BORDER_REPLICATE)
    slow,loam,wet,fibres,crumb=[sample(t,sx/k+1.5,sy/k+1.5) for k,t in grids]
    anomaly=sample(season,(x+42000.)*.1-.5,(y-24000.)*.1-.5)
    tops=sample(canopy,(sx+1.5)*.4-.5,(sy+1.5)*.4-.5)
    shade=blur(np.minimum(1.,tops*.038),2.4)
    why=tag[sl]
    kind=why>>5
    d=dist[sl].astype('f4')-1.
    theta=(why&31).astype('f4')*(np.pi/32.)
    sin,cos=np.sin(theta),np.cos(theta)
    q=seed[ids[sl]]
    u=x*cos+y*sin
    v=y*cos-x*sin
    grain=(kind==3)|(kind==4)
    # Same wheel centres used in pastureLight for the sub-metre pair.
    spacing=18.+6.*((why.astype('i4')*5+2)%3).astype('f4')
    bend=v+1.12*np.sin(.006*x+.004*y)
    run=bend/spacing
    inside=ramp(d,6.5+2.5*q,15.+2.*q)
    tyre=(run-np.rint(run))*spacing
    passMark=np.exp(-.5*(tyre/1.22)**2)
    bands=np.sin(run*2*np.pi+.18*loam)+.63*np.sin(run*3.14159265+.17*wet)
    # Drainage, lodging, missed patches and wheel damage are strongest
    # where the two real observations show high local contrast.
    soil=.33*slow+loam*.49+wet*.31+fibres*.23+crumb*.15
    stress=ramp(soil+.016*anomaly,.47,1.26)
    pattern=np.cos(.092*u+.28*wet+.36*slow)
    passes=2.58*bands+1.81*pattern+1.21*np.cos(.73*v+.47*wet)
    raised=passes-(8.1+3.*q+1.5*wet)*passMark
    rim=blur(d,1.36)
    head=-11.*np.exp(-.5*((rim-6.5-1.55*q)/1.18)**2)
    head+=3.3*np.cos(.94*rim+.29*wet)
    verge=ramp(d,.5,6.)
    area=(.52*anomaly+soil*5.4+stress*6.8+crumb*2.54+fibres*1.6)
    result=np.where(grain,area+(inside*raised+(1.-inside)*head)*( .83+.16*loam),
        area*.91+1.35*np.sin(v*.79+.42*wet)+2.2*soil)
    result*=.85+.15*verge
    result-=10.*(1.-verge)*(.95+.15*loam)
    result-=27.*shade
    result=np.where(kind==0,0.,result)
    outer=ramp(np.minimum(np.minimum(sx,side-1-sx),np.minimum(sy,side-1-sy)),8.,153.)
    # Four DN quantisation. 128 is exactly neutral. Shader gain is
    # 1/220 per code. Avoid any transport tag, relief or crop mutation.
    return np.uint8(np.clip(np.rint(result*outer*.45)*4.+128.,56.,200.))
# Pad blocks to remove all local blur boundary conditions.
step=1000
for j in range(0,side,step):
    for i in range(0,side,step):
        a=max(0,i-15);b=max(0,j-15)
        right=min(side,i+step);top=min(side,j+step)
        h=min(side,top+15)-b;w=min(side,right+15)-a
        tone[j:top,i:right]=makeBlock(a,b,w,h)[j-b:top-b,i-a:right-a]
    print('Rows',j,flush=True)
del ids,grids
print('Relief min, max, std',tone.min(),tone.max(),tone.std(),flush=True)
# Retain the original headers, land and collision payloads byte for
# byte. The third compressed survey plane only exists around Lasham.
with (src/'LashamTiles.bin').open('rb') as f,(dst/'LashamTiles.bin').open('wb') as g:
    assert f.read(8)==b'SDARM001';g.write(b'SDARM002'+f.read(8))
    for j in range(34):
        for i in range(48):
            size,raw,wet,fields=struct.unpack('<4I',f.read(16))
            ground=f.read(size);data=f.read(fields)
            a=i-startX;b=j-startY
            if 0<=a<tiles and 0<=b<tiles:
                old=zlib.decompress(data) if fields else bytes(2*308*308)
                assert len(old)==2*308*308
                data=zlib.compress(old+tone[300*b:300*b+308,300*a:300*a+308].tobytes(),6)
            g.write(struct.pack('<4I',size,raw,wet,len(data)));g.write(ground);g.write(data)
    assert f.read()==b''
print('Finished',(dst/'LashamTiles.bin').stat().st_size,flush=True)
