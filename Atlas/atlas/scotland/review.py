"""Measure outstanding usable Scottish survey pairs by priority and cost.

Reads compact 4 m sample masks, not the original flights. The working
models are the same weighted visibility grids used for the English pass.
"""
from .marginal import overlap,validate
from ..terrain import HOME,SRC,full,cover,stamp,write,scottish
from ..preflight import transfer
from ..room import region
import json,cv2,numpy as np
from pathlib import Path

def holes():
    shape=(1700,1080)
    land=np.zeros(shape,'f4');trees=np.zeros_like(land)
    actual=np.zeros_like(land)
    for e,n in full:
        if n<512000:continue
        i=(e-64000)//600;j=(n+4200)//600
        at=np.s_[j:j+20,i:i+20]
        mask=cover(e,n,200,200,60).reshape(20,10,20,10)
        land[at]=(mask!=0).mean((1,3))
        trees[at]=(mask==2).mean((1,3))
        file=SRC/'metrics/verify_pack'/f'{e}_{n}.npz'
        if file.is_file():
            with np.load(file)as p:
                actual[at]=np.minimum(p['coverage'],p['returns']).reshape(20,20)/360000.
    return land,np.maximum(land-actual,0),trees

def study():
    land,missing,wood=holes()
    missing*=region('Scotland',land.shape)
    flights=np.load(SRC/'priority/density.npz')['km']
    other,home=map(transfer,flights)
    near=np.load(SRC/'priority/interest.npz')['near']
    path=SRC.parents[1]/'cache/metrics/sightline'
    from ..current_vista import load
    a,b=load(path)
    access,views=.76*a['vista']+.24*b['vista']
    low=.76*a['low']+.24*b['low']
    benefit=other+1.5*home
    def report(label,m):
        stamp(label,'area',round(m.sum()*.36),'km2','near',round((m*(near<=10)).sum()*.36),
              'other/home',round((m*other).sum()),round((m*home).sum()),'views',round((m*views).sum()*.36))
    report('all gaps',missing)
    hot=cv2.GaussianBlur(benefit,(0,0),2.6)
    score=np.log1p(benefit)*1.8+.47*np.log1p(hot)+.20*views+.24*access+.69*low+1.4*np.clip(1.-near/16.,0.,1.)+.43*wood
    cand=[]
    for pair in scottish():
        p=pair['dtm'];s=pair.get('dsm')
        if not s or p['metre']<=1.01 or p['native_metre']>1.001 or s['native_metre']>1.001:continue
        if p['dataset']in ('orkney-islands-council-23','hes/luing','outer-hebrides/2019'):continue
        ij,alpha=overlap(p['bounds'])
        if ij is None or (alpha*missing[ij]).sum()<.1:continue
        alpha=np.minimum(validate(p,ij),validate(s,ij))
        gap=np.minimum(missing[ij],alpha)
        if gap.sum()<.28:continue
        cost=p['source_bytes']+s['source_bytes']
        if cost<=0:continue
        key=float((score[ij]*gap).sum()/(cost/20e6+.44)**.84)
        cand.append((key,ij,alpha,cost,p,s))
    stamp('available',len(cand),'pairs',round(sum(c[3]for c in cand)/1.e9,2),'GB')
    cand.sort(key=lambda p:-p[0])
    todo=[];used=0;combined=np.zeros_like(land)
    for budget in [5,10,20,35,50,70,95,130,170,300,500,1500]:
        for row in cand:
            ratio,ij,alpha,cost,p,s=row
            if used+cost>budget*1.e9:continue
            free=np.maximum(0,np.minimum(missing[ij],alpha)-combined[ij])
            if free.sum()<.28:continue
            todo.append(dict(ground=p['key'],surface=s['key'],budget=budget,bytes=cost,
                           km2=round(float(free.sum()*.36),3),near=round(float((free*(near[ij]<10)).sum()*.36),3),
                           km=round(float((benefit[ij]*free).sum()),3)))
            used+=cost;combined[ij]+=free
        report(f'{budget}GB {len(todo)} pairs',combined)
    write(SRC/'metrics/remaining-scotland.json',json.dumps(todo).encode())
if __name__=='__main__':study()
