"""Anonymous frontage rhythm on a single multi-occupancy workshop.

Position evidence is reduced to coarse sections, without any identifiers
or individual premise coordinates. A section means there is room for
an access bay. The decorative shutters are illustrative, not surveyed
entrances. Only a large agricultural or industrial outline can qualify.
"""
import numpy as np
import shapely as sh
from .premises import read
from .observed import UNITS

def centres(x,length):
    x=np.sort(np.asarray(x,dtype=float))
    if len(x)<2 or len(x)>65 or np.ptp(x)<max(5.1,.32*length):return 0
    # Ignore tightly stacked observations. Do not fill empty areas
    # between them with made-up dwellings or equally spaced doors.
    stops=np.r_[0,1+np.flatnonzero(np.diff(x)>=3.32),len(x)]
    mask=0;last=-1000.
    for i,j in zip(stops[:-1],stops[1:]):
        u=float(np.median(x[i:j]))
        digit=max(0,min(15,int((u/length+.5)*16)))
        offset=(digit-7.5)*length/16
        if offset-last<3.67:continue
        last=offset
        mask|=1<<digit
    return mask if mask.bit_count()>=2 else 0

def attach(x,y,g,kinds,notes,stats,rectangles):
    eligible=(g[:,5]==1)|((g[:,5]==3)&(kinds==15))
    idx=np.flatnonzero(eligible&(g[:,3]>=14.)&(g[:,4]>=4.28)&(g[:,3]<=153.))
    if not len(idx):return
    pts=read(x,y,150)
    if not len(pts):return
    tree=sh.STRtree(rectangles(g[idx]))
    left,right=tree.query(sh.points(pts),predicate='within')
    unique=np.bincount(left)[left]==1
    left=left[unique];right=right[unique]
    if len(left)<2:return
    order=np.argsort(right)
    a=left[order];b=right[order]
    div=np.r_[0,np.flatnonzero(np.diff(b))+1,len(a)]
    for i in np.flatnonzero(np.diff(div)>=2):
        first,last=div[i],div[i+1]
        slot=idx[b[first]]
        if slot in notes:continue
        e,n,r,l=g[slot,:4]
        rows=pts[a[first:last]]-[e,n]
        local=rows[:,0]*np.cos(r)+rows[:,1]*np.sin(r)
        mask=centres(local,l)
        if not mask:continue
        notes[slot]=(UNITS,0,0,0,0,0,0,0,0,0,mask&255,mask>>8,0,0)
        stats['workshop']+=1;stats['service_sections']+=mask.bit_count()

