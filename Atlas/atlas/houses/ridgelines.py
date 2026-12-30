"""Measure the direction of a pitched roof independently of plot aspect.

An outline can be deeper than its occupied frontage and mapped dwellings
do not always share their boundary vertices. Use the cross section of
the return near the midline. Avoid inferring a party wall from proximity.
"""
from .masses import *
import numpy as np
def relative(t,layer,side,origin):
    x,y,r,l,w=np.array([(p.x,p.y,p.angle,p.l,p.w) for p in t],'f8').T
    # End samples remain on the inside of the eaves.
    i=np.linspace(-.411,.411,9)
    u=(l[:,None,None]*i[None,None,:])
    v=(w[:,None,None]*i[None,:,None])
    c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
    a=(x[:,None,None]+c*u-s*v-origin[0]).astype('i4').clip(0,side-1)
    b=(y[:,None,None]+s*u+c*v-origin[1]).astype('i4').clip(0,side-1)
    z=layer[b,a]
    return (z.astype('f4')-1)*.2
def pitch(z):
    # Median of the interior strips along a prospective ridge. Trim
    # side extensions, closed chimneys and a single row of moving returns.
    p=np.median(z[:,:,2:7],axis=2)
    core=np.sort(p[:,2:7],axis=1)[:,-2]
    end1=np.mean(p[:,:2],axis=1);end2=np.mean(p[:,7:],axis=1)
    # High on *both* flanks distinguishes a peak from an adjoining building
    # or a plot following a hill. A narrow gable often has just 4–5 cells.
    a,b=core-end1,core-end2
    symmetry=np.minimum(a,b)
    drop=np.mean(p[:,3:6],axis=1)-.5*(end1+end2)
    hi=np.minimum(a,3.2);lo=np.minimum(b,3.2)
    score=.45*symmetry+.275*(hi+lo)
    spread=np.mean(p[:,1:8],axis=1)-np.minimum(end1,end2)
    valid=(core>3.)&(core<18.2)&(np.minimum(end1,end2)>1.78)&(symmetry>=.40)&(drop>.35)&(spread<4.55)
    return np.maximum(-.4,np.where(valid,score,np.minimum(.12,score)))
def samples(seq,surface):
    for o in range(0,len(seq),8192):
        t=seq[o:o+8192]
        z=relative(t,surface.grid,surface.side,(surface.x,surface.y))
        k=(z<0).sum((1,2))<4
        a,b=pitch(z),pitch(z.transpose(0,2,1))
        yield t,z,k,a,b
def candidates(seq):
    return [t for t in seq if t.use in (0,7) and t.meta[4]!=1 and not (t.flags&ANNEX) and
           3.74<min(t.l,t.w) and 4.35<max(t.l,t.w)<=24.5 and t.l*t.w>=24.]
def inspect(seq,surface):
    s=candidates(seq);result=[]
    if not s or surface.grid is None:return result
    for group,z,k,p,q in samples(s,surface):
        for j,t in enumerate(group):
            if k[j]:result.append((t,p[j],q[j]))
    return result
def picture(x,y,width,depth,dst=None):
    import cv2
    from .inspect import view
    from .relief import Surface
    from .pack import ROOT
    X=(x-64000)//12000*12000+64000;Y=(y+4200)//12000*12000-4200
    v=Surface(X,Y,True)
    seq=[t for t in view(X,Y,dst or ROOT/'stage/Houses')if x<t.x<x+width and y<t.y<y+depth]
    z=v.grid[y-v.y:y-v.y+depth,x-v.x:x-v.x+width]
    side=5
    img=cv2.resize(np.minimum(z.astype('f4')*2.75,255).astype('u1'),(width*side,depth*side),interpolation=cv2.INTER_NEAREST)
    img=cv2.cvtColor(img,cv2.COLOR_GRAY2BGR)
    def xy(p):return np.int32(np.round((np.array(p)-[x,y])*side))
    for t in seq:
        cv2.polylines(img,[xy(t.corners())],True,(188,146,62)if t.flags&ATTACHED else (93,102,147),1)
    total=0
    for t,a,b in inspect(seq,v):
        u=np.array([cos(t.angle),sin(t.angle)])*t.l*.42
        c=np.array([t.x,t.y])
        cross=b>a+.47 and b>.73
        col=(80,100,255)if cross else (75,212,94)if a>b+.3 else (81,139,141)
        cv2.line(img,xy(c-u),xy(c+u),col,2,cv2.LINE_AA)
        total+=cross
    print(len(seq),total)
    cv2.imwrite(str(Path(os.environ['W'])/'atlas-check'/'pitches.png'),img[::-1])
if __name__=='__main__':
    import os,sys
    from pathlib import Path
    picture(*map(int,sys.argv[1:]))


def orient(bays,surface,stats):
    # Preserve common party-wall direction. On a free-standing footprint
    # a well-supported cross-ridge can override the longer-edge heuristic.
    if surface.grid is None:return
    seq=[t for t in candidates(bays)if not t.flags&ATTACHED and t.meta[4]not in (3,4,5)]
    # Include garages. With a short end to the street their ridge can
    # run either way. Omitting them turns a pitched roof into a tall slab.
    seq.extend(t for t in bays if t.use==5 and not(t.flags&ANNEX) and t.meta[4]in (0,2)
               and 3.14<=min(t.l,t.w) and 4.18<=max(t.l,t.w)<=18.5)
    for group,z,k,p,q in samples(seq,surface):
        use=k&(q>.87)&(q>p+.55)
        recorded=k&(p>.89)&(p>q+.61)
        for j in np.flatnonzero(use):
            t=group[j]
            t.l,t.w=t.w,t.l
            t.angle=normal(t.angle+pi*.5)
            # LINKED is meaningful in the row branch only. Else use bit 5
            # for a single dominant ridge and omit guessed return gables.
            t.flags|=LINKED
        for j in np.flatnonzero(recorded):
            t=group[j]
            t.flags|=LINKED
        stats['cross_pitch']+=int(use.sum());stats['straight_pitch']+=int(recorded.sum())

def common(bays,surface,stats):
    """Level continuous pitches in short runs, preserving actual steps.

    There are no moves in plan and no new connections here. Only homes
    already identified as sharing a wall can participate. Gaps in either
    outline, changes of width and large storey differences end the run.
    """
    from scipy.spatial import cKDTree
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    sel=[t for t in bays if t.flags&ATTACHED and not t.flags&ANNEX and t.use in(0,7)
         and t.l<18.5 and 3.6<t.w<14.7 and (t.rise>=8 or not t.flags&MEASURED) and t.meta[4]not in (1,6)]
    n=len(sel)
    if n<2:return
    x,y,r,l,w,raw,h,cap,lev,tag=np.array([(t.x,t.y,t.angle,t.l,t.w,t.flags,t.h,t.rise,t.meta[1],t.meta[2])for t in sel],'f8').T
    flags=raw.astype(int);known=(flags&MEASURED)>0
    c=np.cos(r);s=np.sin(r)
    # Require matching ends, near-parallel ridges and similar depths.
    ix,side=np.nonzero((flags[:,None]&np.array([LEFT,RIGHT]))!=0)
    side=side*2-1
    edge=np.column_stack([x[ix]+.5*side*c[ix]*l[ix],y[ix]+.5*side*s[ix]*l[ix]])
    if len(edge)<2:return
    a,b=cKDTree(edge).query_pairs(1.04,output_type='ndarray').T
    if not len(a):return
    i,j=ix[a],ix[b]
    ok=(side[a]*side[b]*(c[i]*c[j]+s[i]*s[j])<-.985)&(abs(w[i]-w[j])<1.55)
    # A step in a mapped height or storey count is deliberate.
    ok&=((lev[i]==0)|(lev[j]==0)|(lev[i]==lev[j]))
    ok&=((tag[i]==0)|(tag[j]==0)|(tag[i]==tag[j]))
    i,j=i[ok],j[ok]
    if not len(i):return
    _,group=connected_components(coo_matrix((np.ones(len(i)),(i,j)),shape=(n,n)),directed=False)
    # Measure absolute crowns. Without paired data keep a common family
    # stock but do not flatten a whole lane on sloping terrain.
    g=surface.ground(x,y)
    h0=g+.1*h
    top=h0+cap*.1
    rel=known & np.isfinite(g)
    m=rel[i]&rel[j]&(abs(h0[i]-h0[j])<=1.13)&(abs(top[i]-top[j])<=.89)
    a,b=i[m],j[m]
    _,steps=connected_components(coo_matrix((np.ones(len(a)),(a,b)),shape=(n,n)),directed=False)
    # Align up to 1 m scatter in the *same* observed roofline. Opposing
    # slopes and major differences in span remain independent.
    def chunks(labels):
        u=np.argsort(labels,kind='stable')
        edges=np.r_[0,np.flatnonzero(np.diff(labels[u]))+1,n]
        for pos in np.flatnonzero(np.diff(edges)>1):yield u[edges[pos]:edges[pos+1]]
    for u in chunks(group):
        fam=sel[int(u[0])].family
        for k in u:sel[k].family=fam
    for u in chunks(steps):
        u=u[np.argsort(top[u])]
        while len(u)>1:
            # Work from the lowest roof so a rise along a hillside can
            # never accumulate into a detached, floating wall plate.
            cut=int(np.searchsorted(top[u],top[u[0]]+1.08,side='right'))
            v=u[:cut];u=u[cut:]
            if len(v)<2:continue
            roof=float(np.median(top[v]))
            eave=float(np.median(h0[v]))
            if roof-eave<.76:continue
            for k in v:
                t=sel[k]
                if abs(t.h-(eave-g[k])*10)>8.2:continue
                plate=max(26,round((eave-g[k])*10))
                rise=max(7,round((roof-g[k])*10)-plate)
                if rise>min(48,t.w*5.4):continue
                t.h=plate;t.rise=rise
                stats['aligned']+=1


def transverse(bays,surface,stats):
    """A shared end does not fix the direction of a roof.

    In gable-fronted rows preserve party-wall flags and front dimensions.
    Shape 6 means a gable over the front elevation. Require two rising
    flanks on most parallel sections. A neighbouring tall chimney, valley
    or pair of hipped ends does not qualify on its own.
    """
    if surface.grid is None:return
    seq=[t for t in bays if t.flags&ATTACHED and t.use in (0,7) and
         not t.flags&ANNEX and t.flags&MEASURED and t.meta[4] in (0,2) and
         t.meta[6]!=3 and 4.35<=t.l<=14.5 and 5.18<=t.w<19.4 and t.h+t.rise>=41]
    t=np.linspace(-.822,.822,9)
    basis=1-np.abs(t);denom=((basis-basis.mean())**2).sum()
    for group,z,valid,p,q in samples(seq,surface):
        ix=np.flatnonzero(valid&(q>.91)&(q>p+.53))
        if not len(ix):continue
        r=z[ix]
        top=np.sort(r[:,:,3:6],axis=2)[:,:,1]
        ends=np.maximum(r[:,:,:2].mean(2),r[:,:,7:].mean(2))
        good=(ends>=1.86)&(top>=3.49)&(top-ends>=.46)
        path=np.median(r[:,1:8],axis=1)
        rise=path@(basis-basis.mean())/denom
        floor=path.mean(1)-basis.mean()*rise
        peak=floor+rise
        predicted=floor[:,None]+rise[:,None]*basis
        error=np.sqrt(np.mean((path-predicted)**2,1))
        shape=(good.sum(1)>=5)&(floor>=2.08)&(rise>=1.12)&(rise<=4.77)&(peak<15.8)&(error<.32*rise)&(error<.572)
        for j in np.flatnonzero(shape):
            b=group[ix[j]]
            if rise[j]>.542*b.l or abs(.10*(b.h+b.rise)-peak[j])>1.52:continue
            k,levels,h,cap,old,wall,roof=b.meta
            target=b.h+b.rise if h else round(peak[j]*10)
            high=cap if cap else round(rise[j]*10)
            if not 9<=high<=min(49,target-24):continue
            b.h=int(target-high);b.rise=int(high)
            b.meta=(k,levels,h,cap,6,wall,roof)
            stats['transverse_row']+=1
