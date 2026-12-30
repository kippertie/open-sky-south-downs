"""Transfer accommodation type to a single physical low-rise plan.

Only an unambiguous footprint match supplies the type. A park boundary,
pitch, or cluster of nearby caravan roofs is never sufficient evidence.
"""
import numpy as np
import shapely as sh
from . import read
from ..observed import LODGE
from ..masses import ANNEX,ATTACHED,LEFT,RIGHT

types={'static_caravan':1,'cabin':2,'chalet':3,'mobile_home':4}

def attach(bounds,g,storeys,heights,notes,stats,rectangles):
    x,y,r,t=bounds
    rows=read(x-16,y-16,r+16,t+16,kinds='structure')
    rows=[v for v in rows if v['subtype']in types and 7.9<=v['geometry'].area<=174 and
          (v['attributes'].get('storeys') or 1)<=1 and (v['attributes'].get('height_m') or 3)<6.8]
    if not len(rows):return
    mapped=np.array([v['geometry'] for v in rows],object)
    bad=~sh.is_valid(mapped)
    if bad.any():mapped[bad]=sh.make_valid(mapped[bad])
    flags=g[:,6].astype('u1')
    eligible=np.isin(g[:,5],[0,5,6])&((flags&(ANNEX|ATTACHED|LEFT|RIGHT))==0)
    idx=np.flatnonzero(eligible&(g[:,3]>=3.52)&(g[:,3]<=19.85)&(g[:,4]>=2.04)&
                      (g[:,4]<=10.73)&(storeys<2)&((heights<=6.75)|(g[:,5]==6)))
    if not len(idx):return
    boxes=rectangles(g[idx])
    ii,jj=sh.STRtree(boxes).query(mapped,predicate='intersects')
    if not len(ii):return
    size=sh.area(sh.intersection(mapped[ii],boxes[jj]))
    ratio=size/np.maximum(.1,sh.area(mapped[ii]))
    coverage=size/np.maximum(.1,sh.area(boxes[jj]))
    # A narrow mobile home can be shifted slightly to measured ground.
    # Both footprints still need to refer to a single matching building.
    was_park=g[idx[jj],5]==6
    keep=((ratio>.585)&(coverage>.61))|(was_park&(ratio>.36)&(coverage>.44))
    ii=ii[keep];jj=jj[keep]
    if not len(ii):return
    pick=(np.bincount(ii)[ii]==1)&(np.bincount(jj)[jj]==1)
    clearances=neighbours(g,idx[jj[pick]],rectangles)
    for i,j,mask in zip(ii[pick],jj[pick],clearances):
        slot=int(idx[j])
        if slot in notes:continue
        subtype=rows[i]['subtype']
        if subtype=='chalet'and g[slot,5]!=6 and (heights[slot]>5.63 or g[slot,3]*g[slot,4]>109):continue
        if subtype=='static_caravan' and (g[slot,3]*g[slot,4]>124 or g[slot,4]>7.92):continue
        # The disjoint record has no solar field, store colour or entrance.
        # Angle byte carries the only additional category needed by both
        # the simulator and the distant aerial painter.
        notes[slot]=(LODGE,0,0,0,0,0,0,0,0,0,int(mask),0,types[subtype],0)
        stats[subtype]+=1
        stats['lodges']+=1

def neighbours(g,slots,rectangles):
    """Probe three strips from each wall. Very close faces stay blank.
    The next two bits choose the least obstructed long face for access.
    Local axes correspond to -y, +x, +y, -x in ridge::Roof::draw."""
    if not len(slots):return np.empty(0,dtype=int)
    a=g[slots]
    c,s=np.cos(a[:,2]),np.sin(a[:,2])
    dx=np.column_stack((s,c,-s,-c))
    dy=np.column_stack((-c,s,c,-s))
    along=a[:,[3,4,3,4]]
    across=a[:,[4,3,4,3]]*.5
    clearance=np.full((len(a),4),5.2)
    # A short corridor extends four metres past each face. The nearest
    # obstruction wins, with no door through a wall or shared corner.
    # Only material overlaps with the central 76% count.
    corridor=np.zeros((len(a),4,5))
    corridor[:,:,0]=a[:,0,None]+dx*(across+2.1)
    corridor[:,:,1]=a[:,1,None]+dy*(across+2.1)
    corridor[:,:,2]=np.arctan2(dy,dx)
    corridor[:,:,3]=4.35;corridor[:,:,4]=.76*along
    row,col=sh.STRtree(rectangles(g)).query(rectangles(corridor.reshape(-1,5)),predicate='intersects')
    other=col!=slots[row//4]
    r=row[other];b=g[col[other]]
    i,j=r//4,r%4
    u,v=dx[i,j],dy[i,j]
    d=(b[:,0]-a[i,0])*u+(b[:,1]-a[i,1])*v-across[i,j]
    f=np.cos(b[:,2]);h=np.sin(b[:,2])
    d-=.5*(abs(f*u+h*v)*b[:,3]+abs(f*v-h*u)*b[:,4])
    np.minimum.at(clearance,(i,j),d)
    blocked=((clearance<1.15)*[1,2,4,8]).sum(1)
    # Side doors are preferable on a long, narrow van. Square chalets
    # often have a neighbour on the long wall and need an end door.
    score=np.minimum(4.,clearance)+np.clip(.46*(along-2*across),0.,1.74)
    preference=np.argmax(score,axis=1)
    return blocked+(preference<<4)
