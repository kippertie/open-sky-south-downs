"""Compute marginal transfer to extend priority flight corridors.
The active COG store is read-only. Plan over the completed phase 3 footprint.
"""
from zone import *
import rasterio as rio
def load_geo(path):
    return [(shape(e['geometry']),int(e['properties']['priority'])) for e in json.load(open(path))['features']]
def marginal():
    previous=prepare(border)+load_geo(priority/'phase3plus.geojson')
    data=[]
    for k in ('dtm','dsm'):
        f=object.__new__(Local);f.root=src/'ceh';f.kind=k
        with rio.open(f.root/(k+'.tif'))as r:
            f.w,_,_,f.n=r.bounds;f.shape=((r.height+255)//256,(r.width+255)//256)
        d=f.root/(k+'.idx');n=np.prod(f.shape)
        f.src=np.memmap(d,'<u8',mode='r',offset=4700,shape=f.shape)
        f.sz=np.memmap(d,'<u4',mode='r',offset=4700+n*8,shape=f.shape)
        f.off=(np.memmap(f.root/(k+'.tif'),'<u8',mode='r',offset=4700,shape=f.shape)>0).astype('u1')
        for _,_,i,j,_,_ in f.jobs(previous,275000):f.off.ravel()[i:j]=1
        data.append(f)
    return data
def cost(data,extra):
    total=0
    for f in data:
        z=f.jobs(extra,275000)
        total+=sum(y-x for *_,x,y in z)
    return total
def main():
    a=argparse.ArgumentParser();a.add_argument('scores',nargs='+',type=float)
    a.add_argument('--write',action='store_true')
    a=a.parse_args();data=marginal()
    for t in a.scores:
        additions=regions(t)
        print('Score',t,'planned extra transfer',round(cost(data,additions)*1e-9,2),'GB',flush=True)
        if a.write:output(priority/'phase4.geojson',additions)
if __name__=='__main__':main()
