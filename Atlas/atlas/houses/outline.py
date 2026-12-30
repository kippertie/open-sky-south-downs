"""Conflate actual outlines and infer which roofs share a wall."""
from collections import defaultdict
from pathlib import Path
import sys,math,zlib,struct
import shapely as sh, numpy as np
from . import premises,read_roofs
from ..terrain import HOME
from bake.maps import axes
# Topographic product suppresses fine separations, so use individual
# mapped outlines when both sources describe a row of houses.
def survey(x,y):
    data=[]
    for f in sorted((HOME/'layers').glob(f'*/{x}_{y}.z')):
        if not f.parent.name.startswith('os_'):continue
        with f.open('rb')as fp:
            while h:=fp.read(4):
                buf=zlib.decompress(fp.read(struct.unpack('<I',h)[0]));i=0
                while i<len(buf):
                    _,k,_,_,size=struct.unpack_from('<qBBfI',buf,i);i+=18
                    if k==71:data.append(buf[i:i+size])
                    i+=size
    if not data:return np.empty(0,dtype=object)
    a=sh.from_wkb(data);invalid=~sh.is_valid(a)
    if invalid.any():a[invalid]=sh.buffer(a[invalid],0)
    a=sh.get_parts(a)
    return a[(sh.area(a)>18)&(sh.get_type_id(a)==3)]
def fringe(g,items,land):
    """Reject the strip of an aggregate building left over behind a row.

    Topographic blocks can absorb small back additions and covered yards.
    A common edge with several mapped homes plus a long, narrow remnant
    is strong evidence of this. End properties, cross courts, a partial
    street with a distinct roof and represented premises remain eligible.
    """
    if len(items)<2 or g.length<22:return False
    with np.errstate(invalid="ignore"):rect=sh.minimum_rotated_rectangle(g)
    if rect.geom_type!='Polygon':return False
    v=sh.get_coordinates(rect)
    u,d=np.diff(v[:3],axis=0)
    if u@u<d@d:u,d=d,u
    length=float(np.linalg.norm(u));width=float(np.linalg.norm(d))
    if length<12.5 or length<2.42*width or width>6.9:return False
    close=sh.intersection(g.buffer(1.83,quad_segs=1),items)
    live=sh.area(close)>1.45
    if live.sum()<2:return False
    # Require overlap along, rather than just at the ends of, the strip.
    u=u/length
    run=sh.get_coordinates(close[live])@u
    if np.ptp(run)<length*.57:return False
    if land is not None and land.grid is not None:
        c=v[:-1].mean(0)
        a=c+np.linspace(-.44,.44,min(48,max(10,int(length))))[:,None]*length*u
        b=a[:,None,:]+np.array([-.31,-.15,0,.15,.31])[None,:,None]*d
        h,trusted=land.above(b[:,:,0],b[:,:,1])
        if trusted:
            heights=(h.astype('f4')-1)*.2
            strong=(np.min(heights,axis=1)>2.05)&(np.ptp(heights,axis=1)<3.5)
            if strong.mean()>.69:return False
    return True
def replace(osm,os,points=None,land=None,stats=None):
    if not len(osm)or not len(os):return os
    index=sh.STRtree(osm)
    i,j=index.query(os,predicate='intersects')
    if not len(i):return os
    ar=sh.area(os);ar1=sh.area(osm)
    cut=sh.area(sh.intersection(os[i],osm[j]))
    use=cut>=np.minimum(ar[i],ar1[j])*.32
    i=i[use];j=j[use];cut=cut[use]
    matched=np.bincount(i,weights=cut,minlength=len(os))
    keep=(matched==0)
    # A partial patch of good OSM mapping should not erase an entire
    # street. Retain distinct residual structures clear of its footprints.
    q=(~keep)&(matched<ar*.61)&(ar-matched>39)
    parts=list(os[keep])
    locator=None
    if q.any():
        bins=defaultdict(list)
        for a,b in zip(i[q[i]],j[q[i]]):bins[a].append(osm[b])
        for k,items in bins.items():
            p=os[k].difference(sh.union_all(items).buffer(.87,quad_segs=1,join_style='mitre'))
            for g in sh.get_parts(p):
                if g.area<=31 or g.area/max(1,g.length)<=1.02 or g.geom_type!='Polygon':continue
                if fringe(g,items,land):
                    if locator is None and points is not None:locator=sh.STRtree(sh.points(points))
                    if locator is None or len(locator.query(g,predicate='contains'))==0:
                        if stats is not None:
                            stats['fringes']+=1
                            stats['fringe_m2']+=round(g.area)
                        continue
                parts.append(g)
    return np.asarray(parts,object)
def fused(x,y,land=None,stats=None):
    osm,m=read_roofs.read(x,y)
    os=survey(x,y)
    ar=sh.area(osm)
    ok=(ar>17)|(((m[:,0]==12)|(m[:,0]==13))&(ar>12))
    osm=osm[ok];m=m[ok]
    # Prefer referenced, specific footprints when a lighter covering
    # building was mapped on top of a more detailed subdivision.
    if len(osm):
        ii,jj=sh.STRtree(osm).query(osm,predicate='intersects')
        mask=ii<jj;ii,jj=ii[mask],jj[mask]
        ar=sh.area(osm)
        keep=np.ones(len(osm),bool)
        if len(ii):
            k=(sh.area(sh.intersection(osm[ii],osm[jj]))>np.minimum(ar[ii],ar[jj])*.54)
            for i,j in zip(ii[k],jj[k]):
                if m[j,0]>1 and m[i,0]==1:keep[i]=False
                elif m[i,0]>1 and m[j,0]==1:keep[j]=False
                elif ar[i]>.86*ar[j]:keep[j]=False
                else:keep[i]=False
        osm=osm[keep];m=m[keep]
    extra=replace(osm,os,premises.read(x,y,190),land,stats)
    return np.concatenate([osm,extra]),np.concatenate([m,np.zeros((len(extra),7),'u1')]),len(os)
def match_points(geom,x,y):
    xy=premises.read(x,y,190)
    points=sh.points(xy)
    ass=defaultdict(list)
    if len(xy) and len(geom):
        t=sh.STRtree(geom)
        # A little tolerance for different registrations. Never assign the
        # same point to two competing footprints.
        i,j=t.query(points,predicate='dwithin',distance=1.4)
        dist=sh.distance(points[i],geom[j])
        centre=sh.distance(points[i],sh.centroid(geom)[j])
        order=np.lexsort((dist+.025*centre,i))
        chosen=order[np.r_[True,np.diff(i[order])>0]] if len(i) else []
        for k in chosen:ass[int(j[k])].append(xy[i[k]])
    return ass
def shared(geoms,meta,centres,areas):
    """Measure actual coincident mapped segments. Use their normal as
    the along-row direction, even for plots deeper than their frontage."""
    links=defaultdict(list)
    n=int((meta[:,0]>0).sum())
    if n==0:return links
    a,b=sh.STRtree(geoms[:n]).query(geoms[:n],predicate='intersects')
    c=(a<b)&(areas[a]>=26)&(areas[b]>=26)&(areas[a]<800)&(areas[b]<800)
    a,b=a[c],b[c]
    if not len(a):return links
    lines=sh.intersection(sh.boundary(geoms[a]),sh.boundary(geoms[b]))
    lengths=sh.length(lines)
    for k in np.flatnonzero(lengths>=2.1):
        i,j=int(a[k]),int(b[k])
        if 11<=meta[i,0]<=18 or 11<=meta[j,0]<=18:continue
        if lines[k].geom_type=='LineString':line=lines[k]
        else:line=max(sh.get_parts(lines[k]),key=lambda a:a.length)
        if line.length<1.8:continue
        p=np.array(line.coords[0]);q=np.array(line.coords[-1])
        u=q-p;d=math.hypot(*u)
        if d<1.6:continue
        u=np.array([u[1],-u[0]])/d
        if np.dot(u,centres[j]-centres[i])<0:u=-u
        mid=(p+q)*.5
        if abs(u@(centres[j]-centres[i]))<2.75:continue
        links[i].append((d,u,mid,j));links[j].append((d,-u,mid,i))
    return links
