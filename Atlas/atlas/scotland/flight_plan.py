"""Select paired native observations on the Scottish mainland.
Evaluate in the simulator's 600 m paging grid. Estimate marginal rather
than total area and give priority to commonly used areas and named ridges.
No individual flights, pilot details or OGN data enter the result.
"""
import sys,time,os,json,shutil,argparse
from pathlib import Path
import numpy as np,cv2
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from atlas.terrain import SRC,full,scottish,stamp,name,intersects,write
from collect import PRIORITY
from native_infill import RIDGES
base=SRC/'scotland'
dest=base/'flight'
def within(s):
    a,b,c,d=s['bounds']
    i=max(0,int((a-64000)//600));j=max(0,int((b+4200)//600))
    r=min(1080,int(np.ceil((c-64000)/600)));t=min(1700,int(np.ceil((d+4200)/600)))
    if i>=r or j>=t:return None
    u,v=np.meshgrid(np.arange(i,r),np.arange(j,t))
    left=64000+600*u;bot=-4200+600*v
    p=np.clip(np.minimum(left+600,c)-np.maximum(left,a),0,600)
    q=np.clip(np.minimum(bot+600,d)-np.maximum(bot,b),0,600)
    alpha=(p*q/360000.)*float(s['coverage'])
    return (v,u),alpha

def build(gb):
    scores=np.load(SRC/'priority'/'interest.npz')
    y,x=np.indices((1700,1080),'f4');x=x*600+64300;y=y*600-3900
    avail=np.zeros(x.shape,'f4')
    for i,j in full:
        if j<517000:continue
        a=(i-64000)//600;b=(j+4200)//600
        avail[b:b+20,a:a+20]=1
    marks=np.zeros(x.shape,'f4')
    for _,e,n,r in PRIORITY+RIDGES:
        mask=(x-e)**2+(y-n)**2
        marks=np.maximum(marks,np.maximum(0,1-mask/(r+2600.)**2))
    f=scores
    gliding=np.clip(np.log1p(cv2.GaussianBlur(f['traffic'].astype('f4'),(0,0),1.45))/np.log(32),0,1)
    heat=.36*f['low']+.147*f['high']+.285*gliding+.085*f['belt']+.13*np.clip(1-f['edge']/8.,0,1)
    heat+=.29*np.clip(1-f['near']/10.,0,1)+.35*marks
    heat*=avail
    groups=scottish()
    options=[]
    for pair in groups:
        p=pair['dtm'];s=pair['dsm']
        if p['metre']<=1.01:
            q=within(p)
            if q is not None:
                ij,alpha=q
                avail[ij]*=1-alpha
            continue
        if p['dataset'] in ('orkney-islands-council-23','hes/luing','outer-hebrides/2019'):continue
        q=within(p)
        if q is None:continue
        ij,alpha=q
        if not np.any(avail[ij]):continue
        cost=p['source_bytes']+s['source_bytes']
        if cost<=0:continue
        options.append((p,s,cost,ij,alpha))
    def gain(c):
        p,s,cost,ij,alpha=c
        free=avail[ij]*alpha
        value=(np.sum(heat[ij]**3*free)*.36)
        # A contiguous hillside and flight density matter more than the
        # maximum number of square kilometres per byte.
        area=free.sum()*.36
        efficiency=(max(.16,area)/max(cost*1e-7,.15))**.44
        score=(value/max(.2,area))*(.57+.43*min(1.,area/6))*min(1.64,efficiency)
        return float(score),float(area)
    ranking=sorted([(gain(c)[0],i)for i,c in enumerate(options)],reverse=True)
    total=0;planning=[];keys=[];km=0;last=0;regions=set()
    # Re-evaluate marginal benefit at extraction to avoid a second purchase
    # of the same terrain where acquisition phases overlap each other.
    reductions=[.72,.53,.38,.29,.21,.158,.117,.084,.057,.038,.02]
    prev=set()
    for threshold in reductions:
        for initial,i in ranking:
            if i in prev:continue
            if initial<threshold:break
            c=options[i];p,s,cost,ij,alpha=c
            if cost+total>gb*1e9:continue
            score,area=gain(c)
            if score<threshold or area<.23:continue
            free=avail[ij]*alpha
            if area<min(.415,.35*alpha.sum()*.36):continue
            if area<.42*(alpha*1.).sum()*.36:continue
            prev.add(i)
            total+=cost;km+=area
            planning.append(dict(ground=p['key'],surface=s['key'],bytes=cost,km2=round(area,3),value=round(score,4)))
            keys.extend([p['key'],s['key']])
            avail[ij]*=1-alpha
            if total-last>8.e9:
                last=total;stamp(len(planning),'pairs est.',round(km,1),'km²',round(total/1.e9,3),'GB',round(score,3))
        stamp('threshold',threshold,len(planning),'pairs',round(km,2),'km²',round(total/1e9,3),'GB')
    dest.mkdir(exist_ok=True)
    if not (dest/'inventory.csv').is_file():shutil.copyfile(base/'inventory.csv',dest/'inventory.csv')
    write(dest/'order.json',json.dumps(planning).encode())
    write(dest/'paired.txt',('\n'.join(keys)+'\n').encode())

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--gb',type=float,default=40.)
    build(p.parse_args().gb)
