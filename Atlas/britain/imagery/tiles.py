"""Drape the composite on 20 m coastal/settlement mapping, retain old survey joins.
Inputs: Britain's packed terrain directory (sibling XC) and mosaic scratch.
"""
from pathlib import Path
import sys,cv2,json,numpy as np
import concurrent.futures as cf
out,tmp=map(Path,sys.argv[1:3])
cv2.setNumThreads(1)
cover=np.memmap(out/'Cover.bin','u1','r',shape=(50000,17500))
ground=np.memmap(out/'Ground.bin','<i2','r',shape=(20000,14000))
rgb=np.memmap(tmp/'summer.rgba','u1','r',shape=(25000,17500,4))
old=set(map(tuple,json.loads((Path(__file__).resolve().parents[2]/'extent.json').read_text())))
horizon=cv2.imread(str(out.parent/'XC/Horizon.jpg'))[::-1,:,::-1].copy()
salt=cv2.imread(str(out.parent/'XC/Water.png'),0)[::-1].copy()
assert horizon.shape==(9600,10800,3)
edge=np.ones(horizon.shape[:2],'u1')
for e,n in old:
    a=(e-226000)//40;b=(n-61800)//40
    edge[b:b+300,a:a+300]=0
edge=cv2.distanceTransform(edge,cv2.DIST_L2,5)
far=np.empty((10200,6480,3),'u1')
water=np.empty(far.shape[:2],'u1')
idx=np.zeros((85,54),'u1')
stats=np.zeros((85,54,2),'i8')
# Merge one fine scene per granule, with primary July overlap preferred.
# Interleave the leading/trailing strips before grading the 20 m detail.
fine=np.zeros((50000,35000,4),'u1')
folder=Path(sys.argv[3])
def load(n):
    f=folder/(n+'.png')
    if not f.is_file():
        if '--partial' in sys.argv:return None
        raise FileNotFoundError(f)
    return json.loads(f.with_suffix('.json').read_text()),cv2.imread(str(f),-1)
with cf.ThreadPoolExecutor(4) as ex:
    names=Path(__file__).with_name('fine.txt').read_text().split()
    names.sort(key=lambda n:abs(int(n[14:16])*30+int(n[16:18])-230))
    for record in ex.map(load,names):
        if not record:continue
        (a,b,u,v),d=record
        view=fine[b:v,a:u]
        for j0 in range(0,v-b,384):
            r=view[j0:j0+384];patch=d[j0:j0+384]
            mask=cv2.compare(patch[:,:,3],r[:,:,3],cv2.CMP_GT)
            cv2.copyTo(patch,mask,r)
print('fine loaded',len(names),flush=True)
# 2 pixel gutters align with the 10 m survey's four sample gutters.
def panel(k):
    j,i=divmod(k,54)
    if '--pilot' in sys.argv and not (27<=i<=35 and 5<=j<=9):return
    e,n=i*12000+64000,j*12000-4200
    # Crop an additional 20-pixel processing halo after local filters.
    xx=e//20-22;yy=n//20-22
    c=np.zeros((644,644),'u1')
    a=max(0,xx);b=max(0,yy);u=min(35000,xx+644);v=min(50000,yy+644)
    if a<u and b<v:
        src=cover[b:v,a//2:u//2]
        c[b-yy:v-yy,a-xx:u-xx:2]=src&15
        c[b-yy:v-yy,a-xx+1:u-xx:2]=src>>4
    far0=far[j*120:j*120+120,i*120:i*120+120]
    water0=water[j*120:j*120+120,i*120:i*120+120]
    if not c[20:-20,20:-20].any():far0[:]=[61,98,112];water0[:]=255;return
    x,y=np.meshgrid(np.arange(644,dtype='f4')*20+e-430,np.arange(644,dtype='f4')*20+n-430)
    def sample(a,dx=0,dy=0,s=40):
        return cv2.remap(a,(x-dx)/s-.5,(y-dy)/s-.5,cv2.INTER_LINEAR)
    sea=(c==0)
    w=sea.astype('u1')*255
    if (e,n) in old:
        col=sample(horizon,226000,61800)
        w=sample(salt,226000,61800)
        col[w>155]=[61,98,112]
    else:
        p=sample(rgb)
        valid=p[:,:,3]>135
        stats[j,i]=[(~sea[22:-22,22:-22]).sum(),((~valid)&(~sea))[22:-22,22:-22].sum()]
        h=sample(ground,0,0,50)*np.float32(.1)
        a=p[:,:,:3].astype('f4')
        # Condition missing pixels on surrounding clear land, then fall
        # back to an elevation-graded tint in the interior of larger holes.
        if not valid.all():
            ok=(valid&(~sea)).astype('f4')
            m=cv2.blur(ok,(29,29))
            near=cv2.blur(a*ok[:,:,None],(29,29))/np.maximum(.001,m[:,:,None])
            upland=np.clip((h-170)/420,0,1)
            tone=np.sin(x*.000572+y*.00135)*4.5+np.sin(x*.0031-y*.00145)*2.6
            for r,(low,high) in enumerate([(127,132),(139,120),(93,100)]):
                mask=~valid
                a[:,:,r][mask]=np.where(m>.035,near[:,:,r],low+(high-low)*upland+tone)[mask]
        q=np.zeros_like(p)
        x0=max(0,xx);y0=max(0,yy);x1=min(35000,xx+644);y1=min(50000,yy+644)
        if x0<x1 and y0<y1:
            q[y0-yy:y1-yy,x0-xx:x1-xx]=fine[y0:y1,x0:x1]
        src=q[:,:,:3].astype('f4')
        fine_mask=q[:,:,3].astype('f4')/255.
        stats[j,i,1]=((~valid)&(fine_mask<.5)&(~sea))[22:-22,22:-22].sum()
        # Retain the wide composite's colour grade while recovering field edges.
        # Upper limit avoids hauling cloud halos or isolated white roofs into adjacent land.
        change=src-a
        change-=cv2.GaussianBlur(change,(21,21),5.)*.65
        a+=np.clip(change,-67,67)*fine_mask[:,:,None]
        luma=cv2.cvtColor(a,cv2.COLOR_RGB2GRAY)
        grain=(luma-cv2.GaussianBlur(luma,(9,9),2.3))*.57
        # Keep roads narrow in footprint at 20 m. Convert the survey
        # classes to tones, not flat opaque vector strokes.
        shifts=np.array([[61,98,112],[0,0,0],[59,79,58],[157,149,142],[159,151,134],
                         [96,94,83],[55,87,99],[157,144,119]],'f4')
        weight=np.array([1,0,.44,.49,.48,.52,.91,.69],'f4')[c][:,:,None]
        a=a*(1-weight)+shifts[c]*weight+grain[:,:,None]*(1-weight)
        a=np.clip(a,15,220)
        if 210000<e<660000 and 45000<n<452000:
            t=np.clip(1-sample(edge,226000,61800)/18,0,1)
            t*=((x>227000)&(x<657000)&(y>62800)&(y<444800))
            t=t*t*(3-2*t)
            prev=sample(horizon,226000,61800)
            a+=(prev-a)*t[:,:,None]
            w=np.rint(w+(sample(salt,226000,61800).astype('f4')-w)*t).astype('u1')
        # The outer survey carries a different colour at sea. Give all
        # open water one base before the animated water pass takes over.
        a[sea]=[61,98,112]
        col=(a+.5).astype('u1')
        idx[j,i]=1
        assert cv2.imwrite(str(out/f'{e}_{n}.jpg'),col[20:-20,20:-20][::-1,:,::-1],[cv2.IMWRITE_JPEG_QUALITY,96,cv2.IMWRITE_JPEG_SAMPLING_FACTOR,cv2.IMWRITE_JPEG_SAMPLING_FACTOR_444])
    far0[:]=cv2.resize(col[22:-22,22:-22],(120,120),interpolation=cv2.INTER_AREA)
    water0[:]=cv2.resize(w[22:-22,22:-22],(120,120),interpolation=cv2.INTER_AREA)
with cf.ThreadPoolExecutor(6) as ex:
    for i,_ in enumerate(ex.map(panel,range(idx.size))):
        if i%540==0:print(i,int(idx.sum()),flush=True)
idx.tofile(out/'Index.bin')
def save(k,a):
    assert cv2.imwrite(str(out/k),a)
save('Water.png',water[::-1])
save('Far.jpg',far[::-1,:,::-1])
np.save(tmp/'coverage.npy',stats)
print('tiles',idx.sum(),'land cells / infilled',stats.sum(axis=(0,1)))
