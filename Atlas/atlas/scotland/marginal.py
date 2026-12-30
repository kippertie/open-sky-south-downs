"""Rank the next Scottish terrain/vegetation pairs against *actual* holes.

Evaluate only available finer surveys on the existing 600 m pages. If an
overview is available, read its valid pixels at intervals before counting
any gains. No waypoints, identities or track geometries are exported.
"""
from ..room import census,region
from ..terrain import SRC,scottish,write
import json,sys,time,argparse
from pathlib import Path
import numpy as np
import rasterio as rio
import cv2
root=SRC/'scotland';folder=root/'extended'

def overlap(bounds):
    a,b,c,d=bounds
    l=max(0,int(np.floor((a-64000)/600)));r=min(1080,int(np.ceil((c-64000)/600)))
    u=max(0,int(np.floor((b+4200)/600)));v=min(1700,int(np.ceil((d+4200)/600)))
    if r<=l or v<=u:return None,None
    x=np.arange(l,r)*600+64000;y=np.arange(u,v)*600-4200
    px=np.clip(np.minimum(x+600,c)-np.maximum(x,a),0,600)
    py=np.clip(np.minimum(y+600,d)-np.maximum(y,b),0,600)
    return np.s_[u:v,l:r],np.outer(py,px).astype('f4')/360000
def validate(p,idx):
    f=root/p['path']
    with rio.open(f) as src:
        h=max(1,int(np.ceil(src.height/10)));w=max(1,int(np.ceil(src.width/10)))
        z=src.read(1,out_shape=(h,w),masked=True)
        v=np.isfinite(z.data)&~np.ma.getmaskarray(z)
        a,b,c,d=src.bounds
    x=a+(np.arange(w)+.5)*((c-a)/w);y=d-(np.arange(h)+.5)*((d-b)/h)
    i=((x-64000)//600).astype(int)-idx[1].start
    j=((y+4200)//600).astype(int)-idx[0].start
    cols=idx[1].stop-idx[1].start
    rows=idx[0].stop-idx[0].start
    q=i[None,:]+j[:,None]*cols
    local=v&(i[None,:]>=0)&(i[None,:]<cols)&(j[:,None]>=0)&(j[:,None]<rows)
    cov=np.bincount(q[local],minlength=rows*cols).reshape(rows,cols)
    return np.clip(cov*((c-a)*(d-b)/(h*w*360000.)),0,1)

def plan(gb,accurate=False):
    land,missing,a,o,l,wood=census()
    free=missing*region('Scotland',land.shape)
    flight=(o+l).astype('f4')
    hot=cv2.GaussianBlur(flight,(0,0),2.3)
    near=np.maximum(0,1-a['near']/16)
    val=.075*a['high']+.261*a['low']+.37*near+.32*np.maximum(0,1-a['edge']/10.)
    val+=.066*wood+.275*np.clip(np.log1p(hot)/np.log(43),0,1)
    reward=val*val+.017*np.minimum(flight,110)
    options=[]
    for pair in scottish():
        p=pair['dtm']
        if 'dsm'not in pair or p['metre']<=1.01:continue
        s=pair['dsm']
        if p['native_metre']>1.001 or s['native_metre']>1.001:continue
        if p['dataset']in ('orkney-islands-council-23','hes/luing','outer-hebrides/2019'):continue
        ij,alpha=overlap(p['bounds'])
        if ij is None or not (alpha*free[ij]).any():continue
        if float(np.sum(alpha*free[ij]*reward[ij]))<.016:continue
        cost=p['source_bytes']+s['source_bytes']
        if cost<=0:continue
        if accurate:
            alpha=np.minimum(validate(p,ij),validate(s,ij))
        else:alpha*=min(p['coverage'],s['coverage'])
        if (alpha*free[ij]).sum()<.041:continue
        opts=(p,s,ij,alpha,cost)
        options.append(opts)
        if len(options)%750==0:print('valid candidates',len(options),flush=True)
    print('candidates',len(options),'GB',round(sum(o[-1] for o in options)/1.e9,1),flush=True)
    def gain(q):
        p,s,ij,alpha,cost=q
        u=alpha*free[ij]
        value=float((u*reward[ij]).sum())
        area=float(u.sum()*.36)
        if area<.0199:return -1,0,0,0
        score=value/((cost/8e6+.26)**.795*(max(.4,area)**.205))
        return score,area,float(np.sum(u*flight[ij])),float((u*(a['near'][ij]<=6.5)).sum()*.36)
    ordered=sorted([(gain(q)[0],i)for i,q in enumerate(options)],reverse=True)
    old=set();total=0;coverage=0;length=0;clubs=0;next_gb=5;records=[]
    for thresh in (5,3,2,1.5,1.2,1,.8,.6,.5,.4,.3,.23,.17,.11,.08,.047,.024,.01,.004,.001,.0002):
        for first,i in ordered:
            if first<thresh:break
            if i in old:continue
            p,s,ij,alpha,cost=options[i]
            if cost+total>gb*1e9:continue
            score,area,dist,vicinity=gain(options[i])
            if score<thresh:continue
            free[ij]*=(1-alpha)
            old.add(i);total+=cost;coverage+=area;length+=dist;clubs+=vicinity
            records.append(dict(ground=p['key'],surface=s['key'],bytes=int(cost),area=round(area,3),
                                value=round(score,4),flight_km=round(dist,3),club_km2=round(vicinity,3)))
            if total/1e9>=next_gb:
                print(next_gb,len(old),round(coverage),round(length),round(clubs),flush=True)
                next_gb+=5
    print('planned',round(total/1e9,3),len(old),round(coverage),round(length),round(clubs),flush=True)
    folder.mkdir(exist_ok=True)
    write(folder/('valid.json' if accurate else 'options.json'),json.dumps(records).encode())
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--gb',type=float,default=120.)
    p.add_argument('--check',action='store_true')
    args=p.parse_args()
    with rio.Env(GDAL_CACHEMAX=64<<20):plan(args.gb,args.check)
