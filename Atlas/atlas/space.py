"""Forecast installed colour sizes from rendered samples and land class mix.
In production the actual byte cap is always enforced independently.
"""
from .surface import scope
from .surface.format import *
from .terrain import cover,full,name,write
import numpy as np,json
from collections import Counter

def matrices():
    tags=sorted(full);ev=scope.score()
    cols=[];scores=[];samples=[];traffic=[];special=[]
    with np.load(SRC/'priority/interest.npz') as archive:
        reg={k:archive[k] for k in ('traffic','belt','near')}
    for i,(x,y) in enumerate(tags):
        sample=(STAGE/'Surface'/(name(x,y)+'.pan'))
        q=cover(x,y,200,200,60).reshape(4,50,4,50).transpose(0,2,1,3).reshape(16,2500)
        cov=np.array([(q==k).mean(1)for k in range(8)]).T
        def amount(layer):
            m=(x-64000)//600;n=(y+4200)//600
            return reg[layer][n:n+20,m:m+20].reshape(4,5,4,5).transpose(0,2,1,3).reshape(16,25)
        k=(PACK/'Houses'/(name(x,y)+'.roof'))
        with k.open('rb')as f:sizes=np.fromfile(f,'<u4',400,offset=16)
        structures=sizes.reshape(4,5,4,5).transpose(0,2,1,3).reshape(16,25).sum(1)/20000.
        fine=(PACK/'Ridges'/(name(x,y)+'.fine'))
        n=fine.stat().st_size/90e6 if fine.is_file() else 0.
        cls=np.column_stack([cov,np.sqrt(structures).clip(0,3.8),np.full(16,n)*(1-cov[:,0])])
        cols.append(cls);scores.append(scope.weights(x,y,ev));traffic.append(amount('traffic').sum(1))
        special.append(np.stack([amount('belt').sum(1),np.sum(amount('near')<=4.4,1)],axis=1))
        if sample.is_file():
            with sample.open('rb')as f:
                tag,a,b,*size=HEADER.unpack(f.read(HEADER.size))
                assert (a,b)==(x,y)
            samples.append((i,size))
    return np.array(cols),np.array(scores),np.array(traffic),np.array(special),samples

def fixed():
    record=json.loads((SRC.parent/'assembled/sizes.json').read_bytes())
    used=record['total']
    # Partial assemblies deliberately contain the shoreline but no
    # .pan files. Subtract only files actually included in this assembly.
    if record['extension'].get('.pan',0):
        folder=SRC.parent/'assembled/Resources/Surface'
        used-=sum(f.stat().st_size for f in folder.glob('*.pan'))
        used-=(folder/'Index.bin').stat().st_size
    return int(used)

def estimate():
    predictors,score,traffic,special,samples=matrices()
    rows=np.asarray([k for k,_ in samples])
    signal=np.array([z for _,z in samples])/1.e6
    def fit(inputs,target,name):
        train=inputs[rows].reshape(-1,inputs.shape[-1]);y=target.ravel()
        pars=np.linalg.lstsq(train,y,rcond=.0005)[0]
        median=np.quantile(np.abs((train@pars)-y),[.5,.95])
        pred=(inputs@pars).clip(0)
        print(name,'coeff',pars.round(2),'error per panel',median.round(3),'train',len(y))
        return pred
    fullres=fit(predictors,signal[:,4:],'high')
    medres=fit(predictors.reshape(-1,2,2,2,2,predictors.shape[-1]).mean((2,4)).reshape(len(score),4,-1),signal[:,:4],'mid')
    used=fixed()
    ground=1.-predictors[:,:,0]
    print('Fixed content',round(used/1.e9,3),'GB. All mid',round(medres.sum()/1000,3),'GB')
    for cut in (.59,.55,.52,.50,.49,.48,.47,.46,.45,.44,.42,.40,.38,0.):
        sel=score>=cut
        high=fullres[sel].sum()/1000
        total=high+medres.sum()/1000
        print('%.2f %d km2 of land, %.1f%% traffic, %d/%d priority points outside. Estimated %.1f GB surface, %.1f GB total'%(
            cut,round(ground[sel].sum()*9),100*traffic[sel].sum()/traffic.sum(),special[~sel].sum(),special.sum(),total,total+used/1e9))
if __name__=='__main__':estimate()
