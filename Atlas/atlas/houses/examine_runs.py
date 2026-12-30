"""Remeasure the longest unresolved runs against the independent elevation,
footprint and local-use evidence. Summaries contain no occupier information.
"""
from . import examine as windows,employment,shopindex
from .pack import *
from ..monuments.rail.structures import oriented
from math import degrees,atan2
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
from pathlib import Path
import sys

def assess(q):
    k='review-'+str(q['id'])
    windows.sample_one((k,q))
    loc=(q['x'],q['y'])
    p=oriented(loc,q['r'])
    span=q['span'];width=q['width']
    outline=sh.Polygon([p(.5*span*x,.5*width*y) for x,y in ((-1,-1),(1,-1),(1,1),(-1,1))])
    s,a=windows.reopen(k)
    shapes=[(v[4][0],round(v[3]),len(v[5]),len(v[6]))for v in a if v[0].intersection(outline).area>.32*min(v[3],outline.area)]
    details=Counter(v['category']for v in employment.read(*outline.bounds)if v['geometry'].intersects(outline))
    fronts=Counter(v['kind'] for v in shopindex.read(*outline.buffer(3).bounds)if v['geometry'].distance(outline)<3)
    x,y=np.meshgrid(np.arange(-.5*span,.5*span,.5),np.arange(-.36*width,.36*width,.75))
    h,fine=s.above(*p(x,y))
    line=np.median(h,axis=0)
    peak=np.quantile(h,.9,axis=0)
    gaps=np.flatnonzero(peak<=12)
    high=np.median(np.maximum(0.,peak-1))*.2
    ok=[]
    for sign in [1,-1]:
        length=.87*span
        for along in [-.31,.31,0]:
            u,v=np.linspace(along*span,0,55),np.linspace(sign*length,sign*(.5*width+.8),55)
            h,fine=s.above(*p(u,v))
            zq=np.quantile(h[0:4],.85)*.2
            height=max(high+9.4,.474*span,zq+3.5)
            risk=np.sum(.2*h>np.linspace(height,.5*high,55)-2.)
            x,y=p(along*span,length*sign)
            d=hypot(x-q['x'],y-q['y'])
            pitch=degrees(atan2(.5*high-height,d))
            yaw=degrees(atan2(q['x']-x,q['y']-y))%360
            ok.append((risk+abs(height-.474*span)*.75+float(along==0),
                f"Range{q['id']} {x:.2f} {y:.2f} {height:.2f} {yaw:.2f} {pitch:.2f} 70 1440 195 {10.62 if sign<0 else 14.32}"))
    print(q['id'],q['land'],q['families'],q['links'],q['types'],'heights',np.round((np.quantile(line,[.12,.5,.88])-1)*.2,1).tolist(),'gaps',len(gaps),'plans',shapes[:12],'use',dict(details),dict(fronts),flush=True)
    return min(ok)[-1]
if __name__=='__main__':
    tag=sys.argv[1] if len(sys.argv)>1 else 'linesJ'
    rows=json.loads((ROOT/'logs'/(tag+'_evidence.json')).read_text())
    deep=[q for q in rows if q['land'] in ('farmyard','industrial','commercial','retail')and q['span']>=50 and q['width']>11]
    with ProcessPoolExecutor(2)as pool:
        seq=list(pool.map(assess,deep))
    (HOME/'atlas/shoprows.txt').write_text('\n'.join(seq)+'\n')
