"""Identify signed opposing one-way carriageways in the existing drive geometry."""

from dataclasses import dataclass

import numpy as np
from scipy.spatial import cKDTree

ORIGIN=np.array([502000.,108000.])
MIN_MEDIAN=3.3
MAX_MEDIAN=53.
MIN_DOT=.94
PROBE=13.


@dataclass
class Span:
    start: np.ndarray
    delta: np.ndarray
    length2: np.ndarray


def road_points(route,index,centre,lo,hi):
    info=route.r[index]
    start=info['first']
    nodes=route.p[start:start+info['n']]
    distance=nodes['s']
    along=np.clip([centre+lo,centre+hi],0.,distance[-1])
    p=np.searchsorted(distance,along,side='right')
    return nodes[max(0,p[0]-1):min(len(nodes),p[1]+1)],along


def span(route,index,centre):
    # Keep the original curve and split the end segments at their region
    # of influence. Sample spacing is coarser than carriageway separation.
    nodes,along=road_points(route,index,centre,-102.,102.)
    internal=nodes['s'][(nodes['s']>along[0])&(nodes['s']<along[1])]
    every=np.r_[along[0],internal,along[1]]
    xy=np.column_stack([np.interp(every,nodes['s'],nodes[k]) for k in ('x','y')])+ORIGIN
    d=np.diff(xy,axis=0)
    return Span(xy[:-1],d,np.maximum(1.e-8,np.einsum('ij,ij->i',d,d)))


def consistent(primary,tangent,other):
    """Check left-hand traffic and parallelism along a short overlap."""
    approach=primary+tangent*np.array([-PROBE,0.,PROBE])[:,None]
    diff=approach[:,None,:]-other.start[None,:,:]
    f=np.clip(np.einsum('ijk,jk->ij',diff,other.delta)/other.length2,0.,1.)
    d=other.start[None,:,:]+other.delta[None,:,:]*f[:,:,None]-approach[:,None,:]
    squared=np.einsum('ijk,ijk->ij',d,d)
    nearest=np.argmin(squared,axis=1)
    shift=d[np.arange(len(approach)),nearest]
    direction=other.delta[nearest]/np.sqrt(other.length2[nearest])[:,None]
    # An opposing British carriageway is to the driver's right.
    across=shift[:,0]*tangent[1]-shift[:,1]*tangent[0]
    along=shift@tangent
    if (np.any(across<MIN_MEDIAN) or np.any(across>MAX_MEDIAN)
            or np.max(across)-np.min(across)>9.5
            or np.any(np.abs(along)>4.8) or np.any(direction@tangent>-MIN_DOT)):
        return None
    return float(across[1])


def candidates(routes,sites,match):
    """Pair only corroborated geometry with a shared signed A/B reference.

    Unresolved, unnamed, ramp and circular paths remain with the previous
    inference. A route can contain paired and unpaired reaches, so return
    evidence per survey gate instead of marking an entire drive one-way.
    """
    answer=np.zeros(len(sites),'?')
    all_idx=[]
    for part,route in enumerate(routes):
        lo,hi=np.searchsorted(sites['area'],[part,part+1])
        s=sites[lo:hi]
        p=match[lo:hi]
        k=s['kind']
        valid=(route.r['one'][s['index']]!=0)&(k>=2)&(k<=6)&(p['ref']>=20000)&(p['ref']<40000)
        valid&=(p['tag']>=2)&(p['tag']<=6)&(p['way']!=0)&(p['flags']&65==0)&(p['extra']&65==0)
        all_idx.append(np.flatnonzero(valid)+lo)
    selected=np.concatenate(all_idx)
    if not len(selected):return answer
    rows=sites[selected]
    m=match[selected]
    xy=np.column_stack([rows[k] for k in ('x','y')]).astype('f8')
    heading=np.column_stack([rows[k] for k in ('dx','dy')]).astype('f8')
    keys=rows['area'].astype('i8')*(1<<32)+rows['index']
    by_ref=m['ref']
    tree=cKDTree(xy)
    others=np.full(len(selected),-1,'i4')
    segments={}
    for i,near in enumerate(tree.query_ball_point(xy,122.)):
        indices=np.asarray(near,dtype='i4')
        keep=(by_ref[indices]==by_ref[i])&(keys[indices]!=keys[i])&(m['way'][indices]!=m['way'][i])
        indices=indices[keep]
        if not len(indices):continue
        direction=heading[indices]@heading[i]
        best=(MAX_MEDIAN+1.,-1)
        for k in indices[direction<=-.82]:
            # Remove adjacent same-number highways that diverge too far
            # before assembling the exact candidate curve.
            offset=xy[k]-xy[i]
            across=offset[0]*heading[i,1]-offset[1]*heading[i,0]
            if not MIN_MEDIAN-7.<across<MAX_MEDIAN+19.:continue
            if k not in segments:
                a=rows[k]
                segments[k]=span(routes[a['area']],a['index'],a['s'])
            score=consistent(xy[i],heading[i],segments[k])
            if score is not None:
                best=min(best,(score,k))
        others[i]=best[1]
    # Opposing intervals can be staggered. The two selected centres need
    # not be mutual nearest neighbours, but the two route directions do.
    for i,other in enumerate(others):
        if other>=0 and others[other]>=0 and keys[others[other]]==keys[i]:
            answer[selected[i]]=True
    # Interpolate one unsignalled gate between two verified sections of
    # the same straight signed route. Section boundaries or the spacing
    # of the opposing samples can briefly hide that opposing geometry.
    paired=answer[selected]
    infill=paired[:-2]&~paired[1:-1]&paired[2:]
    infill&=(keys[:-2]==keys[1:-1])&(keys[1:-1]==keys[2:])
    infill&=(by_ref[:-2]==by_ref[1:-1])&(by_ref[1:-1]==by_ref[2:])
    infill&=(selected[2:]-selected[:-2]==2)&(rows['s'][2:]-rows['s'][:-2]<360.)
    infill&=(np.einsum('ij,ij->i',heading[:-2],heading[1:-1])>.94)
    infill&=(np.einsum('ij,ij->i',heading[1:-1],heading[2:])>.94)
    answer[selected[1:-1][infill]]=True
    return answer
