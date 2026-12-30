"""Marginal detail coverage using only regional statistics."""
from .preflight import transfer
from .english import country
from .terrain import HOME,SRC,full,cover
from .native import slot
import numpy as np,cv2
from rasterio.features import rasterize
from rasterio.transform import Affine

def census():
    data=np.load(SRC/'metrics/verify_pack/coverage.npz')
    topo=np.minimum(data['terrain'],data['vegetation']).astype('f4')/360000
    with np.load(SRC/'priority/interest.npz') as p:
        a={k:p[k]for k in ('low','high','near','edge','belt','traffic')}
    flights=np.load(SRC/'priority/density.npz')['km']
    others,lasham=map(transfer,flights)
    land=np.zeros_like(topo);trees=land.copy()
    for e,n in full:
        i,j=slot(e,n)
        m=cover(e,n,200,200,60).reshape(20,10,20,10)
        land[j:j+20,i:i+20]=(m!=0).mean((1,3))
        trees[j:j+20,i:i+20]=(m==2).mean((1,3))
    xx,yy=np.meshgrid(64300+np.arange(1080)*600,-3900+np.arange(1700)*600)
    core=(xx>=502000)&(xx<526000)&(yy>=108000)&(yy<117000)
    missing=np.maximum(0,land-topo)*(~core)
    return land,missing,a,others,lasham,trees

def region(label,shape):
    geom=country(HOME.parent/'coverage/countries.geojson',label)
    return rasterize([(geom,1)],out_shape=shape,transform=Affine(600,0,64000,0,600,-4200),dtype='uint8')>0
def main():
    land,missing,a,o,l,t=census()
    for name in ('England','Scotland','Wales'):
        p=region(name,land.shape)
        print(name,'km2',round((p*land).sum()*.36),'gaps',round((p*missing).sum()*.36))
        for mask in [a['near']<=10,a['belt']>0,(a['low']>.66),(a['low']>.52),(a['high']>.59),(o+l)>.2,(o+l)>.01,land>0]:
            u=p*missing*mask
            print('gap km², wooded, distance km Lasham and others',*[round(z)for z in [u.sum()*.36,(u*t).sum()*.36,(u*l).sum(),(u*o).sum()]])
if __name__=='__main__':main()
