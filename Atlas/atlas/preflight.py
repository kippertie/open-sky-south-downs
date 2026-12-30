"""Measure delivered survey support and planned overhead coverage.
Only anonymous, coarse counts enter this check. The flight grids count
distance in one-kilometre squares. Apportion by exact area at the 600 m
audit scale to avoid assigning an entire trajectory to a sampled corner.
"""
import argparse,json,struct
from pathlib import Path
import numpy as np
import shapely as sh
from rasterio.features import rasterize
from rasterio.transform import Affine
from .terrain import SRC,full,cover,write,name,HOME
from .surface.scope import score,weights
from .surface.format import PACK,HEADER

def transfer(q):
    # Both grid spacings are integral multiples of 200 m. Each 1 km
    # cell supplies 1/25 of its distance to each 200 m sub-square.
    # The ladder grid is relative to (460000, 91800), offset by
    # (460,96) in prior.traffic. Its southern edge is also -4200 m.
    y=np.arange(5100);x=np.arange(3240)+320
    return np.pad(q,((0,0),(0,2)))[np.ix_(y//5,x//5)].reshape(1700,3,1080,3).sum((1,3))/25
def checkpoint():
    """Reconstruct an interim grid only from matched per-file height checks."""
    topo={k:np.zeros((1700,1080),'u4') for k in ('terrain','vegetation')}
    index=(PACK/'Ridges/Index.bin').read_bytes()
    magic,n,count=struct.unpack_from('<8sII',index)
    assert magic==b'OSHILL01' and len(index)==16+8*n
    for x,y in struct.iter_unpack('<ii',index[16:]):
        i=(x-64000)//600;j=(y+4200)//600
        stat=(PACK/'Ridges'/(name(x,y)+'.fine')).stat()
        with np.load(SRC/'metrics/verify_pack'/(name(x,y)+'.npz')) as p:
            assert tuple(p['tag'])==(stat.st_ino,stat.st_mtime_ns,stat.st_size,3),name(x,y)
            for field,side in [('terrain','coverage'),('vegetation','returns')]:
                topo[field][j:j+20,i:i+20]=p[side].reshape(20,20)
    return topo
def measured(cut,actual=False,interim=False,vista=None):
    topo=checkpoint() if interim else np.load(SRC/'metrics/verify_pack/coverage.npz')
    height,canopy=(topo[k].astype('f4')/360000 for k in ('terrain','vegetation'))
    grid=np.load(SRC/'priority/interest.npz')
    traffic=np.load(SRC/'priority/density.npz')['km']
    priority=score() if not actual else None
    land=np.zeros_like(height)
    pan=np.zeros_like(land)
    extent=np.zeros_like(land)
    legacy=np.zeros_like(land)
    for x,y in sorted(full):
        i=(x-64000)//600;j=(y+4200)//600
        cells=np.s_[j:j+20,i:i+20]
        mask=cover(x,y,200,200,60).reshape(20,10,20,10)
        land[cells]=(mask!=0).mean((1,3))
        extent[cells]=1
        if actual:
            with (PACK/'Surface'/(name(x,y)+'.pan')).open('rb')as q:
                tag,e,n,*sizes=HEADER.unpack(q.read(HEADER.size))
                assert e==x and n==y
                flag=np.array(sizes[4:])>0
        else:flag=weights(x,y,priority)>=cut
        pan[cells]=np.repeat(np.repeat(flag.reshape(4,4),5,0),5,1)
    y,x=np.indices(land.shape,dtype='f4')
    x=x*.6+64.3;y=y*.6-3.9
    # Original Downs core is intentionally omitted from the new native pack.
    legacy[(x>=502)&(x<526)&(y>=108)&(y<117)]=1
    controls={'all':land>0,'near_5km':grid['near']<=5,'core':legacy>0,
              'popular':grid['low']>=.71,'ridgelines':grid['belt']>0}
    reviewed=None
    if vista:
        from .current_vista import load,check
        reviewed=check(vista)
        base,cautious=load(vista)
        def adjusted(k):return .76*base[k]+.24*cautious[k]
        access,visible=adjusted('vista')
        controls.update(popular=adjusted('low')>=.71,overhead=access,views=visible,
            seen_from_elsewhere=visible*(1.-access),open_conservative=cautious['vista'][0],
            views_conservative=cautious['vista'][1],near_10km=grid['near']<=10)
    for b in json.load(open(HOME/'atlas/belts.json')):
        pts=sh.LineString(np.asarray(b['line'])*1000).buffer(b['radius']*1000)
        controls[b['id']]=rasterize([(pts,1)],out_shape=land.shape,transform=Affine(600,0,64000,0,600,-4200),dtype='uint8')>0
    paired=np.minimum(np.minimum(height,canopy),land)
    rows={}
    def row(key,q,scale):
        base=(q*land).sum()
        def pct(m):
            return round(100*float((q*m).sum()/base),3)
        r=rows[key]=dict(amount=round(float(base*scale),2),terrain=pct(np.minimum(land,height)),canopy=pct(np.minimum(land,canopy)),paired=pct(paired),
            outside_core=pct(land*(1.-legacy)),aerial=pct(land*pan),
            with_reference=pct(np.maximum(paired,legacy*land)))
        print(key,*(r[k]for k in r))
    for key,zone in controls.items():row(key,zone,.36)
    for i,s in [(0,'others'),(1,'Lasham')]:
        q=transfer(traffic[i])
        row(s,q,1.)
        rows[s]['grid_km']=round(float(traffic[i].sum()),2)
        rows[s]['extent_km']=round(float((extent*q).sum()),2)
        print(s,'grid km, extent km, 1 m surface km',round(traffic[i].sum()),round((extent*q).sum()),round((q*pan).sum()))
    if vista and check(vista)!=reviewed:raise RuntimeError('Sightline review changed during the coverage check')
    target='checkpoint.json' if interim else 'delivered.json' if actual else 'forecast.json'
    write(SRC/'metrics'/target,json.dumps(dict(cut=None if actual else cut,actual=actual,
        interim=interim,reviewed_sightlines=bool(vista),sightline_id=reviewed,groups=rows),indent=2).encode())

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--cutoff',type=float,default=.45)
    p.add_argument('--actual',action='store_true')
    p.add_argument('--checkpoint',action='store_true')
    p.add_argument('--vista',type=Path)
    a=p.parse_args()
    measured(a.cutoff,a.actual or a.checkpoint,a.checkpoint,a.vista)
