"""Compare the next raw Scottish pairs on mapped flights and lower approaches.

Do not fetch a second copy of any native tile. The candidate indices come
from validated overview footprints, and the study is independent of any
new native rasters being collected.
"""
from .marginal import *
import math,os
dst=root/'approaches'
def choose(limit=83):
    land,missing,a,o,l,wood=census()
    free=missing*region('Scotland',land.shape)
    flight=(o+l).astype('f4')
    hot=cv2.GaussianBlur(flight,(0,0),1.6)
    near=sat(1.-a['near']/13.)
    belt=sat(1.-a['edge']/9.)
    reward=.67*np.minimum(flight,160)+.18*np.minimum(hot,49)
    reward+=.29*a['low']+.078*a['high']+.52*near+.19*belt+.20*wood
    taken=set((folder/'paired.txt').read_text().split())
    options=[]
    for pair in scottish():
        p=pair['dtm'];s=pair.get('dsm')
        if not s or p['metre']<=1.01 or p['native_metre']>1.001 or s['native_metre']>1.001:continue
        if p['dataset']in ('orkney-islands-council-23','hes/luing','outer-hebrides/2019'):continue
        ij,alpha=overlap(p['bounds'])
        if ij is None or not (alpha*free[ij]).any():continue
        if float(np.sum(alpha*free[ij]*reward[ij]))<.012:continue
        cost=p['source_bytes']+s['source_bytes']
        if cost<=0:continue
        alpha=np.minimum(validate(p,ij),validate(s,ij))
        if (alpha*free[ij]).sum()<.041:continue
        if p['key'] in taken:
            assert s['key'] in taken
            free[ij]*=1-alpha
            continue
        assert s['key'] not in taken
        options.append((p,s,ij,alpha,cost))
    def gain(t):
        p,s,ij,alpha,cost=t
        v=alpha*free[ij]
        score=float((reward[ij]*v).sum())/((cost/5.e6+.95)**.85)
        if v.sum()<.18:score=0
        return score
    order=sorted(range(len(options)),key=lambda i:-gain(options[i]))
    def estimate(mode):
        free0=free.copy()
        tracks=total=area=prox=0.;keyset=set();queue=[]
        for pct in ([1,.8,.43,.18,0.] if mode else [0.]):
            for i in (order if mode else prev):
                if i in keyset:continue
                p,s,ij,alpha,cost=options[i]
                if total+cost>limit*1.e9:continue
                q=alpha*free0[ij]
                score=float((q*reward[ij]).sum())/((cost/5.e6+.95)**.85)
                if score<=pct or q.sum()<.18:continue
                total+=cost;keyset.add(i)
                d=float((q*flight[ij]).sum())
                z=float(q.sum()*.36)
                club=float((q*(a['near'][ij]<8.)).sum()*.36)
                area+=z;tracks+=d;prox+=club
                queue.append(dict(ground=p['key'],surface=s['key'],bytes=int(cost),area=round(z,3),
                                  flight_km=round(d,3),club_km2=round(club,3),value=round(score,4)))
                free0[ij]*=1.-alpha
        print('approaches' if mode else 'general',len(queue),round(total/1.e9,2),'GB',round(area),'km2',
              round(tracks),'flight km',round(prox,1),'km2 near sites',flush=True)
        return queue
    by={q[0]['key']:i for i,q in enumerate(options)}
    prev=[by[r['ground']]for r in json.loads((folder/'valid.json').read_bytes())if r['ground'] in by]
    alternative=estimate(False)
    picked=estimate(True)
    dst.mkdir(exist_ok=True)
    assert not (dst/'paired.txt').exists()
    for label,data in [('general',alternative),('flights',picked)]:
        write(dst/(label+'.json'),json.dumps(data).encode())
def sat(a):return np.minimum(1.,np.maximum(0.,a))
def install(label):
    assert label in ('general','flights')
    rows=json.loads((dst/(label+'.json')).read_bytes())
    if label=='flights':
        # Prioritise the residual holes by the clubs too. Some cover
        # limited slivers, so the transfer-only ranking left them out.
        old={q['ground']for q in rows}
        rows=[q for q in json.loads((dst/'general.json').read_bytes())
              if q['club_km2']>.02 and q['ground']not in old]+rows
    keys=[k for v in rows for k in (v['ground'],v['surface'])]
    assert set(keys).isdisjoint((folder/'paired.txt').read_text().split())and len(keys)==len(set(keys))
    assert sum(r['bytes'] for r in rows)<=90e9
    assert not (dst/'paired.txt').exists()
    write(dst/'paired.txt',('\n'.join(keys)+'\n').encode())
    write(dst/'inventory.csv',(folder/'inventory.csv').read_bytes())
    print('chosen',len(keys)//2)
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--choose')
    a=parser.parse_args()
    if a.choose:install(a.choose)
    else:
        with rio.Env(GDAL_CACHEMAX=64<<20):choose()

