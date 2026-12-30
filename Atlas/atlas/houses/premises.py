"""Index only point geometry from OS Open UPRN, in BNG metres.
The spelling of a source address or its unique ID is never needed.
A cluster is evidence for occupancy, not proof of dwelling type or a wall.
"""
from .read_roofs import cache
import numpy as np,zipfile,sys
folder=cache/'points'
def collect():
    folder.mkdir(exist_ok=True)
    with zipfile.ZipFile(cache/'properties.zip')as z:
        name,=[n for n in z.namelist()if n.endswith('.csv')]
        total=0;coords=[]
        with z.open(name)as f:
            next(f)
            while True:
                a=np.loadtxt(f,delimiter=',',usecols=(1,2),dtype='f4',max_rows=1000000,ndmin=2)
                n=len(a);total+=n
                coords.append(a)
                if n<1000000:break
        a=np.concatenate(coords);del coords
    a=a[(a[:,0]>64000)&(a[:,0]<712000)&(a[:,1]>-4200)&(a[:,1]<1015800)]
    key=(((a[:,0]-64000)//12000)+((a[:,1]+4200)//12000)*54).astype('i4')
    order=np.argsort(key,kind='stable');keys,starts=np.unique(key[order],return_index=True)
    n=0
    for k,v,w in zip(keys,starts,list(starts[1:])+[len(order)]):
        x=int(k%54)*12000+64000;y=int(k//54)*12000-4200
        points=np.unique(a[order[v:w]],axis=0)
        np.save(folder/f'{x}_{y}.npy',points)
        n+=len(points)
    print(total,'records',len(a),'in atlas extent',n,'unique point locations over',len(keys),'tiles')
def read(x,y,margin=145):
    parts=[]
    for u in range(x-12000,x+12001,12000):
        for v in range(y-12000,y+12001,12000):
            f=folder/f'{u}_{v}.npy'
            if f.exists():
                a=np.load(f)
                take=(a[:,0]>=x-margin)&(a[:,0]<x+12000+margin)&(a[:,1]>=y-margin)&(a[:,1]<y+12000+margin)
                if take.any():parts.append(a[take])
    return np.concatenate(parts).astype('f8') if parts else np.zeros((0,2))
if __name__=='__main__':collect()
