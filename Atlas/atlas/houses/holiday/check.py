"""Compare the actual fitted dwellings with mapped building outlines."""
from ..decorate import *
from .fit import read
from .views import targets
from scipy.spatial import cKDTree
from .coverage import block
from ..pack import name
from bake.maps import axes
import sys
def visit(label,e,n):
    x,y=block(e,n)
    p=ROOT/'stage/Houses'/(name(x,y)+'.roof')
    a=plans(p.read_bytes(),False)[2]
    a=a[(np.hypot(a[:,0]-e,a[:,1]-n)<162)&(a[:,5]==6)]
    if not len(a):return
    g=read(e-180,n-180,e+180,n+180,kinds='structure')
    poly=np.array([r['geometry']for r in g if r['geometry'].area>7.9],object)
    pt,l,w,angle=axes(poly)
    d,j=cKDTree(pt).query(a[:,:2])
    r=rectangles(a)
    inter=sh.area(sh.intersection(poly[j],r))
    rat=inter/sh.area(poly[j]);pct=inter/sh.area(r)
    print(label,len(a),'L W nearest dist cover %',np.round(np.quantile(np.c_[a[:,3:5],d,rat,pct],[.05,.5,.95],axis=0),2).tolist())
    for k in np.argsort(np.hypot(a[:,0]-e,a[:,1]-n))[:10 if label in ('Island','Selsey')else 2]:
        h=j[k]
        print(' ',*(f'{s:.2f}'for s in [a[k,0]-e,a[k,1]-n,a[k,3],a[k,4],a[k,2],l[h],w[h],angle[h],rat[k],pct[k]]))
for t in targets:
    if t[0] in sys.argv:visit(*t)
