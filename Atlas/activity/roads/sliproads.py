"""Use 2025 DfT counts on the actual road carrying the count point.
A ramp can have exactly the same number as the motorway. Separate those
samples before interpolating the through road or estimating uncounted turns.
"""
import numpy as np
from scipy.spatial import cKDTree
from carriageway_pairs import ORIGIN

def project(s, routes, point, detail=False):
    """Distance to the piece of the actual curve represented by this gate."""
    route=routes[s['area']]
    r=route.r[s['index']]
    i=r['first']
    p=route.p[i:i+r['n']]
    span=p['s'][-1]
    n=max(3 if span>250 else 1,int(np.ceil(span/(171. if r['kind']<=4 else 320.))))|1
    u=float(s['s'])
    reach=.5*span/n+.05
    j,k=np.searchsorted(p['s'],[u-reach,u+reach])
    q=p[max(0,j-1):k+1]
    a=np.column_stack((q['x'],q['y'])).astype('f8')+ORIGIN-point
    d=np.diff(a,axis=0)
    ds=np.maximum(1.e-6,np.diff(q['s']))
    t=-(d*a[:-1]).sum(1)/np.maximum(1.e-8,(d*d).sum(1))
    t=np.clip(t,np.maximum(0.,(u-reach-q['s'][:-1])/ds),np.minimum(1.,(u+reach-q['s'][:-1])/ds))
    pos=a[:-1]+t[:,None]*d
    dist2=(pos*pos).sum(1)
    if detail:
        i=np.argmin(dist2)
        return (float(np.sqrt(dist2[i])),float(q['s'][i]+t[i]*ds[i]),pos[i],d[i]/max(.01,np.linalg.norm(d[i])))
    return np.sqrt(dist2.min())

def branch(p):
    return (p['tag']>=16)&(p['tag']<=20)

def associate(s,p,routes,t):
    # Test the ramp and the mainline independently. In particular a point
    # in the central reservation can be quite far from *both* carriageways.
    link=branch(p)
    motorway=t[:,4]<=1
    xy=np.column_stack((s['x'],s['y']))
    near=cKDTree(xy[link]).query(t[:,1:3],distance_upper_bound=110.)[0]
    samples=np.flatnonzero(motorway&(near<110.)&(t[:,3]>0))
    valid=np.flatnonzero((s['kind']<=4)&(p['way']>0)&(p['ref']>0))
    tree=cKDTree(xy[valid])
    counts={}
    for j,candidates in zip(samples,tree.query_ball_point(t[samples,1:3],118.)):
        k=valid[candidates]
        group=k[p['ref'][k]==t[j,3]]
        if not link[group].any():continue
        other,ramp=1.e5,1.e5
        for i in group:
            d=project(s[i],routes,t[j,1:3])
            if link[i]:
                if d<ramp:location=i;ramp=d
            else:other=min(other,d)
        # Very clear evidence on a narrow diverge can be nearer to
        # the mainline. Ambiguous median or stacked roads stay unresolved.
        if ramp<=14. and (other>=max(23.,ramp+14.) or (ramp<=3.5 and other>=max(11.,ramp+9.))):
            counts[j]=int(location)
    return counts

def assign(s,p,t,counts,volume,shares,source,nearest,offset,one):
    """Apply measured one-way flows, or the typical turn proportion of
    a two-way main-road total for comparable measured links. An identified
    slip with its own reading is kept out of the through-road interpolation.
    """
    link=branch(p)
    direct=np.zeros(len(s),bool)
    rows=np.array(list(counts),dtype='i8')
    gate=np.array(list(counts.values()),dtype='i8')
    if len(rows)==0:
        volume[link]*=np.where(one[link],.185,.37)
        return {}
    # A slip-road count covers a single direction on a one-way way.
    # Estimate separate one- and multi-lane proportions from those counts,
    # dropping isolated records with no same-number parent road nearby.
    lanes=p['lanes']>=2
    signed=link&(source==1)
    ratio=volume[gate].astype('f8')
    usable=one[gate]&signed[gate]&(offset[gate]<6500)&(ratio>4000)
    observed=t[rows,6]/np.maximum(1,ratio)
    usable&=(observed>.004)&(observed<.75)
    stats={}
    # Motorway access takes its cue from a motorway, even where there is
    # no road number on an approach.
    group=np.where((p['tag']==16)|(p['ref']//10000==1),0,1)
    for c in (0,1):
        sample=usable&(group[gate]==c)
        whole=sample.sum()
        for n in (0,1):
            data=observed[sample&(lanes[gate]==n)]
            typical=np.median(data if len(data)>=12 else observed[sample]) if whole else .185
            key=('motorway','A road')[c]+(' single',' multi')[n]
            stats[key]=dict(examples=len(data),share=round(float(typical),5))
            region=link&(group==c)&(lanes==n)
            volume[region]*=np.where(one[region],typical,2.*typical)
    # Propagate a direct reading only along the very same local approach.
    # Never spread it to all four arms of the junction with that road number.
    route=s['index'].astype('i8')+(s['area'].astype('i8')<<32)
    chain=np.flatnonzero(link)
    best=np.full(len(chain),np.inf)
    take=np.full(len(chain),-1)
    for j,i in counts.items():
        at=np.flatnonzero(((route[chain]==route[i])|(p['way'][chain]==p['way'][i]))&(p['ref'][chain]==p['ref'][i]))
        dist=np.hypot(s['x'][chain[at]]-t[j,1],s['y'][chain[at]]-t[j,2])
        ok=(dist<900)&(dist<best[at])
        best[at[ok]]=dist[ok]
        take[at[ok]]=j
    good=take>=0
    ii=chain[good];jj=take[good]
    direct[ii]=True
    volume[ii]=t[jj,6]
    shares[ii]=t[jj,7:]/np.maximum(1,t[jj,6,None])
    source[ii]=1
    nearest[ii]=t[jj,0]
    offset[ii]=best[good]
    stats.update(stations=len(counts),direct=int(direct.sum()),approaches=int(link.sum()))
    return stats
