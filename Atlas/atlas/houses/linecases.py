"""Get neighbouring plans and source shapes for sparse settlement runs."""
from .inspect import *
from .linear import plans as domestic
from .outline import read_roofs
from ..terrain import full,SRC
from . import agriculture
from collections import Counter
import json,sys
import numpy as np
def one(q,limit=6):
    x,y=map(int,q['tile'].split('_'))
    cx,cy=q['x'],q['y']
    u=np.array([np.cos(q['r']),np.sin(q['r'])])
    p=np.array([cx,cy]);w=q['span']*.5
    line=sh.LineString([p-u*w,p+u*w])
    seq=[t for t in view(x,y)if line.distance(sh.Point(t.x,t.y))<=max(4.,q['width']*.4)]
    print(q['tile'],cx,cy,'span',round(w*2.),'count',q['count'],q['density'],'clear' if q['weak'] else 'walls',flush=True)
    print('  packed',[(round(float((np.array([t.x,t.y])-p)@u)),round(t.l,1),round(t.w,1),t.use,t.meta[0],t.flags,t.h,t.rise,t.family)for t in sorted(seq,key=lambda t:(t.x-cx)*u[0]+(t.y-cy)*u[1])][:limit])
    g=survey(x,y)
    cut=g[sh.dwithin(g,line,1.)];o,t=read_roofs.read(x,y)
    mask=sh.dwithin(o,line,1.);f=o[mask]
    def report(v):return [(round(a),round(b),round(c))for a,b,c in zip(sh.area(v),sh.length(v),sh.area(sh.oriented_envelope(v)))][:limit]
    print('  OS',len(cut),report(cut),'OSM',len(f),report(f),'tags',t[mask,0].tolist()[:limit])
    agg=[a['subtype']for a in agriculture.read(*line.buffer(6).bounds)if line.distance(a['geometry'])<1.25]
    pts=SRC/'roofs/points'/f'{x}_{y}.npy';npt=0
    if pts.is_file():
        points=np.load(pts);npt=int(sh.dwithin(sh.points(points),line,5.).sum())
    print('  premises',npt,'farm',dict(Counter(agg)))
if __name__=='__main__':
    d=json.loads((ROOT/'logs/linesH.json').read_bytes())['examples']
    for i in map(int,sys.argv[1:]):one(d[i])
