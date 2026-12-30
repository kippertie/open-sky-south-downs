"""Regression views for long contiguous frontages on sample village circuits.

Find chains of visually aligned envelopes after the actual binary round trip.
Probe for a band of low survey returns across most of a roof, including at a
join. Counts are screening indicators, not a census of housing or occupancy.
No address points or personal data are required for this test.
"""
from .inspect import view,ROOT,original
from .relief import Surface
from .masses import *
import os,argparse,json
from pathlib import Path
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from concurrent.futures import ProcessPoolExecutor
from ..terrain import name,stamp,write
from collections import Counter,defaultdict
TOWNS=[
  ('Bentworth',466557,140157,475),('Lasham',467499,142437,470),('Herriard',466340,146026,560),
  ('Chawton',470869,137673,520),('Medstead',465561,137159,900),('Alton',471737,139347,875),
  ('Cheriton',458287,128487,560),('Chilbolton',439275,139954,745),
  ('Wherwell',438955,140983,715),('Clatford',436193,142258,570),('Andover',436467,145530,1370),
  ('Stockbridge',435588,135099,680),('Avebury',410022,169901,640),('Marlborough',418749,169055,1080),
  ('Aldbourne',426501,175740,750),('Lambourn',432652,178924,795),
  ('Hungerford',433785,168532,735),('EastGarston',436515,176861,650),
  ('Bibury',411685,206645,700),('Burford',425205,212235,685),('Corfe',396072,82009,535),
  ('Wool',384707,86631,750),('Lulworth',382447,80893,620),
  ('Challock',601184,150514,725),('Caernarfon',248130,362531,590),
  ('Portmoak',318852,701013,585),('Aboyne',352597,798592,680)]
def lines(seq):
    # Follow compatible ridge ends, including those which touch only
    # because the eaves extend beyond the underlying walls.
    n=len(seq)
    if not n:return []
    p=np.array([(t.x,t.y)for t in seq])
    l,w,r=np.array([(t.l,t.w,t.angle)for t in seq]).T
    d=np.column_stack([np.cos(r),np.sin(r)])
    ends=np.vstack([p+d*l[:,None]*.5,p-d*l[:,None]*.5])
    a,b=cKDTree(ends).query_pairs(3.5,output_type='ndarray').T
    i,j=a%n,b%n
    dt=np.sum(d[i]*d[j],1)
    dx=ends[a]-ends[b]
    along=np.sum(dx*d[i],1)*np.where(a<n,1.,-1.)
    cross=np.abs(dx[:,0]*d[i,1]-dx[:,1]*d[i,0])
    yes=(i!=j)&(np.abs(dt)>.989)&(along>=-.85)&(along<1.4)&(cross<np.minimum(w[i],w[j])*.41)
    mat=coo_matrix((np.ones(yes.sum(),bool),(i[yes],j[yes])),shape=(n,n))
    count,labels=connected_components(mat,directed=False)
    chain=defaultdict(list)
    for i,v in enumerate(labels):chain[v].append(seq[i])
    return chain.values()
def band(seq,land):
    g=max(seq,key=lambda q:q.l)
    c,s=cos(g.angle),sin(g.angle)
    uv=np.array([((q.x-g.x)*c+(q.y-g.y)*s,(q.y-g.y)*c-(q.x-g.x)*s,q.l,q.w)for q in seq])
    a,b,ls,ws=uv.T
    l=np.min(a-ls/2);r=np.max(a+ls/2)
    ref=float(np.mean(b))
    x=g.x+c*(l+r)*.5-s*ref;y=g.y+s*(l+r)*.5+c*ref
    size=r-l
    if size<15.8:return None
    result=dict(e=round(x,2),n=round(y,2),length=round(float(size),1),angle=round(g.angle,4),
        portions=len(seq),kinds=[int(t.meta[0])for t in seq],uses=[int(t.use)for t in seq],
        shared=sum(bool(t.flags&ATTACHED)for t in seq),surveyed=False,gap=0.)
    if land.grid is None:return result
    u=np.arange(l+.6,r-.6,.25)
    i=np.argmin(np.abs(u[:,None]-a[None,:])/ls,1)
    v=b[i,None]+np.linspace(-.37,.37,11)[None,:]*ws[i,None]
    X=np.floor(g.x+u[:,None]*c-v*s-land.x).astype('i4')
    Y=np.floor(g.y+u[:,None]*s+v*c-land.y).astype('i4')
    if np.any((X<0)|(Y<0)|(X>=land.side)|(Y>=land.side)):return result
    h=land.grid[Y,X]
    if (h>0).mean()<.89:return result
    result['surveyed']=True
    present=(h>=15).mean(1)>.64
    absent=((h>0)&(h<10)).mean(1)>.7
    gaps=np.diff(np.r_[False,absent,False].astype('i1'))
    spans=[]
    for p,q in zip(np.flatnonzero(gaps==1),np.flatnonzero(gaps==-1)):
        if p<12 or q+12>=len(u) or q-p<4:continue
        if present[max(0,p-24):p].sum()<9 or present[q:q+24].sum()<9:continue
        spans.append((q-p,p,q))
    if spans:
        _,p,q=max(spans);j=(p+q)//2
        result['gap']=round((q-p)*.25,2)
        result['cut']=[round(g.x+u[j]*c-b[i[j]]*s),round(g.y+u[j]*s+b[i[j]]*c)]
    return result
def go(args):
    x,y,towns,folder,prior=args
    land=Surface(x,y)
    def filterall(seq):
        return [v for v in seq if v.use in (0,1,3,7) and 3.15<=v.w<16.5 and v.l>=3.55
                and not(v.flags&ANNEX)and v.meta[0]not in(11,12,13,14,15,16,17,18)]
    cells={'now':filterall(view(x,y,folder))}
    if prior:cells['then']=filterall(original(x,y))
    out={}
    for n,e,b,r in towns:
        result={}
        for tag,seq in cells.items():
            p=[k for k in seq if (k.x-e)**2+(k.y-b)**2<r*r]
            tested=[rec for g in lines(p)if (rec:=band(g,land))]
            tested.sort(key=lambda m:(m['gap'],m['length']),reverse=True)
            result[tag]=dict(boxes=len(p),chains=len(tested),
                 long=sum(v['length']>=25 for v in tested),
                 long_single=sum(v['length']>=25 and v['portions']==1 for v in tested),
                 measured=sum(v['surveyed']for v in tested),
                 gaps=sum(v['gap']>=1.5 for v in tested),
                 examples=tested)
        out[n]=result
    return out
def cell(a,b):return (a-64000)//12000*12000+64000,(b+4200)//12000*12000-4200
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--root',type=Path,default=ROOT/'stage/Houses')
    p.add_argument('--jobs',type=int,default=3);p.add_argument('--prior',action='store_true')
    p.add_argument('--output',type=Path,default=ROOT/'logs/fronts.json')
    a=p.parse_args()
    blocks=defaultdict(list)
    for site in TOWNS:
        b=cell(*site[1:3])
        if (a.root/(name(*b)+'.roof')).exists():blocks[b].append(site)
    with ProcessPoolExecutor(a.jobs) as pool:
        tasks=[(*k,v,a.root,a.prior)for k,v in blocks.items()]
        fields={k:v for w in pool.map(go,tasks)for k,v in w.items()}
    write(a.output,json.dumps(fields,indent=1,default=lambda v:v.item()).encode())
    for label in ('then','now'):
        stats=Counter()
        for v in fields.values():
            stats.update({k:m for k,m in v.get(label,{}).items() if k!='examples'})
        if stats:stamp(label,len(fields),dict(stats))
if __name__=='__main__':main()
