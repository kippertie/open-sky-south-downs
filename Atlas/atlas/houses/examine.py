"""Small, repeatable study windows for comparing the roof inference rules."""
from .pack import *
from .flightcheck import CASES
from . import purpose
from concurrent.futures import ProcessPoolExecutor
import sys

dest=ROOT/'cache/study/near'
def sample_one(args):
    index,q=args
    p=dest/(str(index)+'.npz')
    if p.exists():return
    x,y=q['x'],q['y']
    x0=int((x-64000)//12000*12000+64000);y0=int((y+4200)//12000*12000-4200)
    s=Surface(x0,y0)
    if s.grid is None:return
    g,m,_=fused(x0,y0,s,collections.Counter())
    group=sh.dwithin(g,sh.Point(x,y),125)
    g=g[group];m=m[group]
    a,b=match_points(g,x0,y0),axes(g)
    links=shared(g,m,b[0],sh.area(g))
    near=sh.dwithin(g,sh.Point(x,y),max(16,q['span']*.7))
    urban=cKDTree(b[0]).query_ball_point(b[0],85,return_length=True)>=16
    # Keep the small elevation window on disk locally, with numerical
    # premises coordinates in projected metres. Never ship this cache.
    x1=max(s.x,min(s.x+12400-500,round((x-250)/10)*10));y1=max(s.y,min(s.y+12400-500,round((y-250)/10)*10))
    j,i=y1-s.y,x1-s.x
    np.savez_compressed(p,key=[x0,y0],origin=[x1,y1],z=s.grid[j:j+500,i:i+500],
        ground=s.levels[j//2:j//2+250,i//2:i//2+250],sparse=s.sparse[j//5:j//5+100,i//5:i//5+100],
        outline=sh.to_wkb(g[near],hex=True).astype(str),meta=m[near],urban=urban[near],
        points=json.dumps([list(map(list,a.get(int(t),())))for t in np.flatnonzero(near)]),
        shared=json.dumps([[ [float(d),list(n),list(mid),int(k)]for d,n,mid,k in links.get(int(t),())]for t in np.flatnonzero(near)]))
    print(index,len(g[near]))
def reopen(index):
    s=Surface.__new__(Surface)
    with np.load(dest/(str(index)+'.npz'))as f:
        s.x,s.y=f['origin'];s.side=500
        s.grid=f['z'];s.levels=f['ground'];s.sparse=f['sparse']
        g=sh.from_wkb(f['outline'].astype(object));meta=f['meta']
        a,b=axes(g),sh.area(g)
        points=json.loads(str(f['points']));joint=json.loads(str(f['shared']))
        urban=f['urban']
        xx,yy=f['key']
    return s,[(poly,pos,(l,w,r),area,tags,pts,linked,city)for poly,pos,l,w,r,area,tags,pts,linked,city in zip(g,*a,b,meta.tolist(),points,joint,urban)]
def priority(q,params):
    p,xy,(l,w,r),a,m,pts,linked,urban=params
    return (p.distance(sh.Point(q['x'],q['y']))+3*(not pts)+4*(l<14)+2*(len(pts)<3))
from functools import lru_cache
@lru_cache(1)
def source_rows():return json.loads((ROOT/'logs/linesI.json').read_bytes())['examples']
def target(index):
    seq=source_rows()
    s,options=reopen(index)
    return s,min(options,key=lambda p:priority(seq[index],p))
def summary(index):
    s,(g,pos,dims,a,m,pts,linked,urban)=target(index)
    x,y,l,w,r=axis(pos,dims,linked,pts,g)
    c=cos(r);t=sin(r)
    local=[((u-x)*c+(v-y)*t,(v-y)*c-(u-x)*t)for u,v in pts]
    print(index,round(x),round(y),round(l,1),round(w,1),round(a/(l*w),2),m[0],len(pts),len(linked),[round(float(u),1)for u,v in sorted(local)])
    if 'trial' in sys.argv:
        from .notches import cuts
        from .ridgelines import orient
        n=ceil(l/.55);u=(np.arange(n)+.5)*l/n-l*.5;v=np.arange(-5,6)[:,None]*(w*.067)
        h,fine=s.above(x+u*c-v*t,y+u*t+v*c)
        cuts0=cuts(h,l/n)
        stats=collections.Counter()
        out=list(fit(g,pos,dims,a,m,pts,linked,urban,s,stats))
        if cuts0:
            print(' valleys',[(round(float(i*l/n-l*.5),2),round(float(j*l/n-l*.5),2))for i,j in cuts0],dict(stats))
            orient(out,s,stats);profiles(out,s,stats)
            for p in out:
                print(' plan %6.2f %6.2f   %5.2f by %5.2f h%3.1f+%3.1f u%d-%d flags%d '%((p.x-x)*c+(p.y-y)*t,(p.y-y)*c-(p.x-x)*t,p.l,p.w,p.h*.1,p.rise*.1,p.use,p.meta[0],p.flags))
        return
    if 'profile' in sys.argv:
        u,v,mask,_,_=sample(g,x,y,l,w,r,s)
        z,fine=s.above(x+u*c-v[:,None]*t,y+u*t+v[:,None]*c)
        print('loc/ mapped depth/ actual depth/ median/ p75/ upper mid/ mean front, rear')
        for i in range(0,len(u),2):
            col=z[:,i:i+2].astype(float)*.2-.2
            core=col[(abs(v)<w*.32)]
            print('%5.1f %4.1f %4.1f %4.1f %4.1f %4.1f %4.1f %4.1f'%(u[i],mask[:,i:i+2].mean()*w,(col>2).mean()*w,np.median(core),np.percentile(core,75),np.median(col[abs(v)<w*.16]),np.median(col[v<-.15*w]),np.median(col[v>.15*w])))
def main():
    cases=[int(k)for k in sys.argv[1:] if k.isdigit()]or CASES
    if 'grid' in sys.argv:
        dest.mkdir(parents=True,exist_ok=True)
        seq=json.loads((ROOT/'logs/linesI.json').read_bytes())['examples']
        with ProcessPoolExecutor(4)as pool:list(pool.map(sample_one,[(i,seq[i])for i in cases]))
    elif 'keys' in sys.argv:print(*sorted(set(name(*np.load(dest/(str(i)+'.npz'))['key'])for i in cases)))
    else:
        for i in cases:summary(i)
if __name__=='__main__':main()
