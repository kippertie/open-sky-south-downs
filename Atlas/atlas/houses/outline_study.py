"""Check ridge directions and connected components from real fitted plans."""
from .examine import *
from . import ridgelines as ridges
from .inspect import view
def report(case):
    s,(g,xy,dims,a,m,pts,joint,urb)=target(case)
    p=np.load(dest/(str(case)+'.npz'))
    x,y=p['key'];boxes=list(view(x,y))
    seq=[t for t in boxes if t.use==0 and t.flags&ATTACHED and g.distance(sh.Point(t.x,t.y))<1.]
    for group,z,valid,A,B in ridges.samples(seq,s):
        for t,q,k,i,j in zip(group,z,valid,A,B):
            if not k:continue
            if 'all' not in sys.argv and not j>.7:continue
            print('%6d %d,%d  %4.1f %4.1f  %3.1f+%3.1f  %.2f %.2f  '%(case,t.x,t.y,t.l,t.w,t.h/10,t.rise/10,i,j),
             np.round(np.median(q[2:7],axis=0),1).tolist())
if __name__=='__main__':
    for case in [int(t)for t in sys.argv[1:]if t.isdigit()]or CASES:report(case)
