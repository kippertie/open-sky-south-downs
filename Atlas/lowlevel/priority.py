"""Build a nested 600 m detail map from distinct traces per kilometre.
Only the aggregate counts are needed. Leave the G6 core in its own hands."""
import csv,json,sys,collections,math
import numpy as np
from pathlib import Path
from scipy.ndimage import maximum_filter
def generate(footprint,extent,path,binary):
    base=json.loads(Path(extent).read_text())
    origin=(min(k[0] for k in base),min(k[1] for k in base))
    assert origin==(244000,79800)
    valid=np.zeros((580,660),bool)
    for e,n in base:
        i,j=(e-origin[0])//600,(n-origin[1])//600
        valid[j:j+20,i:i+20]=True
    x,y=np.meshgrid(np.arange(660)*600+244000,np.arange(580)*600+79800)
    core=(x>=502000)&(x<526000)&(y>=108000)&(y<117000)
    h=np.zeros((348,396),np.int32)
    flights=np.zeros_like(h,dtype=float)
    for row in csv.DictReader(open(footprint)):
        i,j=(int(row['west_m'])-origin[0])//1000,(int(row['south_m'])-origin[1])//1000
        if i<0 or i>=396 or j<0 or j>=348 or not valid[(5*j+2)//3,(5*i+2)//3]:continue
        h[j,i]=int(row['traces']);flights[j,i]=float(row['travel_km'])
    peak=maximum_filter(h,size=3,mode='constant')
    ranked=np.where(peak>=50,3,np.where(peak>=20,2,np.where(peak>=10,1,0)))
    def pads(a):
        r=np.repeat(np.repeat(a,5,0),5,1).reshape(580,3,660,3)
        return r.max(axis=(1,3))
    tiers=pads(ranked);near=pads(peak);focus=pads(h)
    tiers[core|~valid]=0
    assert (tiers[core]==0).all()
    Path(binary).write_bytes(tiers.astype('u1').tobytes())
    with open(path,'w') as f:
        w=csv.writer(f);w.writerow(['id','e','n','tier','peak','local'])
        for j,i in zip(*np.nonzero(tiers)):w.writerow((j*660+i,x[j,i],y[j,i],tiers[j,i],near[j,i],focus[j,i]))
    for q in (3,2,1):
        covered=np.repeat(np.repeat((tiers>=q)|core,3,0),3,1).reshape(348,5,396,5).mean(axis=(1,3))
        print(q,int((tiers>=q).sum()),'pages',round((tiers>=q).sum()*.36,2),'km2','plus core',int(np.sum((covered==1)&(h>0))),'visited cells fully covered',round(flights[covered==1].sum(),1),'km')
if __name__=='__main__':generate(*sys.argv[1:])
