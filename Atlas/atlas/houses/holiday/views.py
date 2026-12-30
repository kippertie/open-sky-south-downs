"""Low and circuit-height approaches to mapped clusters. BNG, metres."""
from ...monuments.sample import evaluate
from ..decorate import plans,DEST
from ..pack import name
from .coverage import block
import numpy as np
import math
targets=[
 ('Island',461498,85313), ('Selsey',484300,93802), ('Purbeck',397928,90991),('East',418240,91056),
 ('IslandPark',457612,81781),('IslandWest',459311,84865),('IslandCabin',457738,81863),
 ('Mobile',464373,339612),('WelshCabin',271746,331877),('Kent',602903,170454),
 ('KentLodges',602581,170968),('Gwynedd',258684,320292),('Jurassic',370787,82755),
 ('Dorset',366531,76507),('Gower',259693,187622),('Lyme',346135,90749),('Solent',451072,92801)]
def run():
    views=[]
    for n,(title,x,y)in enumerate(targets):
        a=plans((DEST/(name(*block(x,y))+'.roof')).read_bytes(),False)[2]
        j=np.argmin((a[:,0]-x)**2+(a[:,1]-y)**2)
        u,v,r,l,w=a[j,:5]
        r+=(1 if n%2 else -1)*.745
        if math.cos(r)<0:r+=math.pi
        for near,d,h in [(False,89,38),(True,19.,6.87)]:
            p=(u+d*math.sin(r),v-d*math.cos(r))
            views.append((title+('Close'if near else ''),p,(u,v),r,d,h,n))
    raw=evaluate([p for v in views for p in v[1:3]]).reshape(-1,2)
    for (title,(x,y),_,r,d,h,n),(src,dst)in zip(views,raw):
        angle=math.degrees(math.atan2(dst['z']+1.64-(max(0.,src['z'])+h),d))
        print(f'{title} {x:.2f} {y:.2f} {h:.2f} {(-math.degrees(r))%360:.2f} {max(-57,min(9,angle)):.2f} 67 1680 {173+n} {13.14 if n%3 else 10.42}')
if __name__=='__main__':run()
