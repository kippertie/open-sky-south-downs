"""Re-forecast both priority and blanket coverage from delivered block headers.

Hold back the same systematically dispersed grid the producer uses for early
feedback. Retain exact bytes wherever possible. This is a planning estimate.
Nothing here modifies a panel or relaxes packaging or integrity checks.
"""
from .space import fixed,matrices
from .terrain import full,SRC,name,write
from .surface.format import HEADER,INDEX,RECORD,PACK
import json
import numpy as np

def forecast(cut=.36):
    tags=sorted(full)
    x,score,_,_,_=matrices()
    dims=x.shape[-1]
    mid=x.reshape(-1,2,2,2,2,dims).mean((2,4)).reshape(len(tags),4,dims)
    lengths=np.zeros((len(tags),20),dtype='i8')
    have=np.zeros(len(tags),bool)
    checks=np.array([(37*((a-64000)//12000)+23*((b+4200)//12000))%19==0 for a,b in tags])
    rendered=np.zeros_like(score,bool)
    for i,(a,b) in enumerate(tags):
        stem=name(a,b)
        file=PACK/'Surface'/(stem+'.pan')
        log=SRC/'surface/pack'/(stem+'.json')
        if not file.exists() or not log.exists():continue
        rec=json.loads(log.read_text())
        with file.open('rb') as f:sig,e,n,*values=HEADER.unpack(f.read(HEADER.size))
        assert sig==b'OSVSTA01' and (e,n)==(a,b)
        if file.stat().st_size!=rec['bytes']+HEADER.size or sum(values)!=rec['bytes']:continue
        rendered[i]=np.array(rec['steps'])==1
        lengths[i]=values
        have[i]=True
    assert have.sum()>=10
    def fit(xs,ys,mask):
        # Homogeneous land panels and the fraction of coast cells have
        # different storage densities. Account for the fixed water cost.
        coast=np.minimum(1,(1-xs[:,:,0])*11)
        xx=np.dstack((xs,coast))
        def regress(take):
            a=xx[take];b=ys[take]
            pars=np.linalg.lstsq(a,b,rcond=.0005)[0]
            return np.maximum(0,xx@pars)
        pred=regress(mask)
        tested=mask&checks[:,None];train=mask&~checks[:,None]
        stats={'panels':int(mask.sum()),'check':int(tested.sum())}
        if train.sum()>250 and tested.sum()>35:
            test=regress(train)
            err=test[tested]-ys[tested]
            stats.update(holdout_bias_pct=round(float(100*err.sum()/ys[tested].sum()),2),
                    holdout_median_mb=round(float(np.median(np.abs(err))/1e6),3))
        return np.where(mask,ys,pred),stats
    central,midtest=fit(mid,lengths[:,:4],np.broadcast_to(have[:,None],mid.shape[:2]))
    near,neartest=fit(x,lengths[:,4:],rendered)
    wire=INDEX.size+len(tags)*(RECORD.size+HEADER.size)
    shared=fixed()
    gb=lambda n:round(float(n/1e9),3)
    def alternative(sel):
        area=(1-x[:,:,0])[sel].sum()*9
        count=np.count_nonzero(sel)
        size=wire+central.sum()+near[sel].sum()
        return dict(land_km2=int(round(area)),chosen=int(count),surface=gb(size),
                    total=gb(shared+size),under250=gb(250000000000-shared-size))
    profile=score>=cut
    current=np.where(have[:,None],rendered,profile)
    report=dict(complete=int(have.sum()),GB=gb(int(lengths.sum())+int(have.sum())*HEADER.size),
        existing=gb(shared),middle=midtest,near=neartest,
        estimate=alternative(current),blanket=alternative(np.ones_like(profile,bool)),
        tiers={str(c):alternative(score>=c)for c in (.48,.4,.36,.32,.3,.27,.21,.15)})
    if have.all():
        assert report['estimate']['total']==gb(lengths.sum()+wire+shared)
    return report

if __name__=='__main__':
    record=forecast()
    print(json.dumps(record,indent=2))
    write(SRC/'metrics/size-forecast.json',json.dumps(record,indent=2).encode())
