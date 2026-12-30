"""Fit domestic masses to observed frontages rather than repeating one roof.
An addressable point alone never creates a new building. Subdivision requires
a sequence compatible with the mapped envelope. Preserve gaps observed in
the metre survey; ignore short holes such as glass roof lights and chimneys.
"""
import numpy as np,cv2,shapely as sh
from math import floor,ceil,hypot,atan2,sin,cos,pi,sqrt
from dataclasses import dataclass
from bake.roofplans import divide
# These flags are also defined in Ridge.hpp.
FITTED,ATTACHED,ANNEX,MEASURED,OSM,LINKED,LEFT,RIGHT=(1,2,4,8,16,32,64,128)
def limit(a,b,c):return max(b,min(c,a))
def normal(r):return (r+pi)%(2*pi)-pi
def seed(x,y):return ((int(x*.41)*2357)^(int(y*.39)*3923))&65535
@dataclass(slots=True)
class Bay:
    x:float
    y:float
    angle:float
    l:float
    w:float
    use:int
    flags:int
    family:int
    meta:tuple
    h:int=0
    rise:int=0
    runs:int=0
    def corners(self):
        c,s=cos(self.angle),sin(self.angle)
        return [(self.x+c*i-s*j,self.y+s*i+c*j)for i,j in ((-.5*self.l,-.5*self.w),(.5*self.l,-.5*self.w),(.5*self.l,.5*self.w),(-.5*self.l,.5*self.w))]
def kind(k,area,l,w,occupied,urban):
    if k in (11,15):return 1 if not urban or k==11 else 3
    if k in (12,13,18):return 5 if k!=18 else 6
    if k==14:return 2
    if k in (16,17):return 3
    if k==8:return 3 if l>22 else 0
    if 2<=k<=10:return 0
    if area>465 or w>18:return 3 if urban else 1
    if not occupied and (area<43 or w<3.75):return 5
    if not occupied and not urban and (area>151 or l>20):return 1
    if not occupied and urban and l>20:return 3
    return 0
def axis(xy,dims,linked,locations,g):
    x,y=xy;l,w,r=dims
    theta=None
    if linked:
        d,n,p,j=max(linked,key=lambda t:t[0])
        theta=atan2(n[1],n[0])
    if len(locations)>1:
        q=np.asarray(locations)
        u,v=(q-q.mean(0)).T
        a=.5*atan2(2*u.dot(v),u.dot(u)-v.dot(v))
        dr=abs(cos(r-a))
        span=np.ptp(u*cos(a)+v*sin(a))
        spread=np.ptp(u*sin(a)-v*cos(a))
        if span>3.4 and spread<max(3.25,.34*span) and ((w<=13 and span>.25*l) or len(q)>2):
            if dr>.865:theta=r if len(q)==2 or dr>.998 else a
            elif dr<.32 and (span>.37*w or len(q)>2) and l/w<2.45:theta=r+pi*.5
            elif len(q)>2 and span>.55*l:theta=a
    if theta is None:return x,y,l,w,r
    if abs(sin(r-theta))<.018:return x,y,l,w,r
    if abs(cos(r-theta))<.018:return x,y,w,l,normal(r+pi*.5)
    if abs(cos(r-theta))>.962 or abs(sin(r-theta))>.962:
        c,s=cos(theta),sin(theta)
        p=sh.get_coordinates(g)-xy
        u,v=p.T
        i=u*c+v*s;j=v*c-u*s
        dx=.5*(i.max()+i.min());dy=.5*(j.max()+j.min())
        return x+dx*c-dy*s,y+dx*s+dy*c,np.ptp(i),np.ptp(j),theta
    if abs(cos(r-theta))<.65:return x,y,w,l,normal(r+pi/2)
    return x,y,l,w,r
def units(coords,l,w,classification):
    # Flatted buildings often contain several point records very close
    # together. Never turn a vertical stack into a row of tiny cottages.
    if len(coords)<2 or classification in (4,5,8,9,10) or l<7.9 or w>23 or l>170:return []
    points=sorted((float(a),float(b))for a,b in coords if -l*.5-1.3<=a<=l*.5+1.3)
    if len(points)<2:return []
    rows=[points[0]]
    for a,b in points[1:]:
        if a-rows[-1][0]<3.1:
            p,q=rows[-1];rows[-1]=(.5*(a+p),.5*(b+q))
        else:rows.append((a,b))
    if len(rows)<2 or len(rows)>27:return []
    sites,v=zip(*rows)
    spacing=(sites[-1]-sites[0])/(len(rows)-1)
    if not (3.35<=spacing<=16.9 and 3.6<=l/len(rows)<=18.8):return []
    if max(v)-min(v)>max(5,.46*w):return []
    if len(rows)<=3 and sites[-1]-sites[0]<.25*l:return []
    return list(sites)
def sample(g,x,y,l,w,r,surface):
    # Interior occupancy sampled on a rotated lattice. Include the core
    # of an enclosing wall only once at the edge of a projection.
    c=cos(r);s=sin(r)
    nx=max(6,int(ceil(l/.55)));ny=max(5,int(ceil(w/.55)))
    dx=l/nx;dy=w/ny
    u=(np.arange(nx)+.5)*dx-l/2;v=(np.arange(ny)+.5)*dy-w/2
    outline=np.zeros((ny,nx),'u1');paths=[]
    for ring in sh.get_rings(g):
        a,b=(sh.get_coordinates(ring)-[x,y]).T
        paths.append(np.rint(np.column_stack((((a*c+b*s)+l/2)/dx-.5,((b*c-a*s)+w/2)/dy-.5))*32).astype('i4'))
    cv2.fillPoly(outline,paths,1,shift=5)
    # Grow an outline only as far as the measured roof permits. This
    # is what recovers an alley lost in a generalised building polygon.
    gaps=None
    if surface.metre(x,y):
        a=u[None,:];b=v[:,None]
        z,fine=surface.above(x+a*c-b*s,y+a*s+b*c)
        if fine:
            valid=outline.astype(bool)
            raised=(z>=12)&valid
            clear=(z>0)&(z<11)&valid
            profile=valid.sum(0)
            gaps=(clear.sum(0)>.67*np.maximum(3,profile))&(raised.sum(0)<.19*profile)
            agreement=raised.sum()/max(1,valid.sum())
            if agreement<.085 and clear.sum()>.89*valid.sum():return u,v,outline,[(0,nx)],True
            if agreement>.34:
                # Allow for sub-metre registration differences at the
                # eaves. A slender downpipe or roof light does not split a row.
                support=cv2.dilate(raised.astype('u1'),np.ones((3,3),'u1'))
                outline&=support
    gaps=outline.sum(0)<max(1.,ny*.09) if gaps is None else gaps|(outline.sum(0)==0)
    edge=np.diff(np.r_[False,gaps,False].astype('i1'))
    cuts=list(zip(np.flatnonzero(edge==1),np.flatnonzero(edge==-1)))
    return u,v,outline,[(a,b)for a,b in cuts if (b-a)*dx>1.35],False
def fit(g,xy,dims,area,tags,locations,linked,urban,surface,count,purpose=0):
    source=tags[0]
    k=purpose or source
    if purpose:
        tags=(purpose,*tags[1:])
        # A choice of workshop doors never rotates the entire roof.
        x,y=xy;l,w,r=dims
    else:x,y,l,w,r=axis(xy,dims,linked,locations,g)
    c,s=cos(r),sin(r);fam=seed(x,y) or 1
    use=kind(k,area,l,w,len(locations),urban)
    if use==5 and k in (0,1) and linked and area>=21 and l>3.31 and w>4.53 and surface.metre(x,y):
        # An unaddressed member of a tall shared row may otherwise be
        # misclassified as a flat shed between two pitched houses.
        z=surface.grid[int(y-surface.y),int(x-surface.x)]
        if z>=25 and any(span>=.55*w for span,_,_,_ in linked):use=0
    flag=FITTED|(OSM if source else 0)
    if linked and use==0:
        for span,n,mid,_ in linked:
            dx=(mid[0]-x)*c+(mid[1]-y)*s
            if abs(n[0]*c+n[1]*s)>.91 and abs(dx)>.5*l-1.9 and span>max(2.2,.33*w):
                flag|=(LEFT if dx<0 else RIGHT)|ATTACHED|LINKED
        if flag&ATTACHED:
            fam=seed(round(x/95)*95,round(y/95)*95)or 1
            count['mapped_shared']+=1
    fill=min(1,area/max(.01,l*w))
    if min(l,w)<1.94:return
    pts=[((p[0]-x)*c+(p[1]-y)*s,(p[1]-y)*c-(p[0]-x)*s)for p in locations]
    if k in (0,1,2,3) and not linked and 2<=len(pts)<=25 and 15.4<=l<=138 and 5.65<=w<=25.5 and fill>=.51 and surface.metre(x,y):
        from .notches import group
        parts=list(group(g,x,y,l,w,r,pts,tags,flag,fam,surface,count))
        if parts:
            yield from parts
            return
    if k in (0,1,2,3,6,7) and len(pts)>=2 and (w>14.6 or use==3) and max(l,w)>15 and not flag&ATTACHED:
        from .compounds import cluster
        parts=list(cluster(g,x,y,l,w,r,pts,tags,flag,fam,surface,count))
        if parts:
            yield from parts
            return
    if use in (1,3) and 8<=min(w,l)<=85 and max(w,l)<165 and area>217 and (
        fill<.882 or (max(w,l)>35 and surface.metre(x,y))):
        from .courtyards import wings
        parts=wings(g,x,y,l,w,r,tags,use,flag,fam,surface,count)
        if parts:
            yield from parts
            return
    if max(l,w)>180 or w>63 or (use in (1,3) and fill<.79 and area>220):
        for a,b,u,v,t in divide(g,x,y,l,w,r):
            yield Bay(a,b,t,u,v,use if use else 3,flag,fam,tags)
        return
    row=units(pts,l,w,k)if use==0 else []
    simple=not row and (l<14 or use not in (0,1,3) or k in (4,5,8,9,11,12,15,16)) and (
        fill>.765 or min(w,l)<5 or area<60 or use not in (0,3))
    if simple:
        # Shared wall ends stay put, free gables make room for fascias.
        inset=.17 if flag&ATTACHED else min(.28,l*.028)
        scale=1. if (flag&ATTACHED)else min(.999,sqrt(fill)+.02)
        low=0 if flag&LEFT else inset
        high=0 if flag&RIGHT else inset
        off=(low-high)*.5
        yield Bay(x+c*off,y+s*off,r,max(1.8,l*scale-low-high),max(1.8,w*min(.995,sqrt(fill))-.24),use,flag,fam,tags)
        return
    u,v,mask,gaps,empty=sample(g,x,y,l,w,r,surface)
    if empty and not locations and not 2<=k<=10:count['no_return']+=1;return
    if empty:gaps=[]
    step=l/len(u);dy=w/len(v)
    intervals=[];left=0
    for i,j in gaps:
        if (i-left)*step>=2.9:intervals.append((left,i))
        left=j
    if (len(u)-left)*step>=2.9:intervals.append((left,len(u)))
    if not intervals:return
    if len(intervals)>1:count['roof_gaps']+=len(intervals)-1
    for left,right in intervals:
        a=left*step-l/2;b=right*step-l/2
        division=[pt for pt in row if a-1<=pt<=b+1]
        indices=[left]
        for p,q in zip(division,division[1:]):
            i=round(((p+q)/2+l/2)/step)
            if min(i-indices[-1],right-i)*step>=3.32:indices.append(i)
        # Only the explicit building=terrace class supports inferring
        # house divisions in the absence of sufficient geometric points.
        if k==7 and len(indices)==1 and 11<=b-a<=120:
            indices=list(np.round(np.linspace(left,right,round((b-a)/6.6)+1)[:-1]).astype(int))
        indices.append(right)
        if len(indices)>2:count['frontage_splits']+=len(indices)-2
        for n,(i,j)in enumerate(zip(indices,indices[1:])):
            area0=mask[:,i:j];ny,nx=area0.shape
            occ=np.flatnonzero(area0.sum(1)>nx*.50)
            if len(occ)<3:occ=np.flatnonzero(area0.sum(1)>.22*nx)
            if not len(occ):continue
            d,e=int(occ[0]),int(occ[-1]+1)
            core=area0[d:e,:]
            # Trim the ends of L-shaped buildings where an offset wing
            # would otherwise prolong the main ridge into the next plot.
            occupied=np.flatnonzero(core.sum(0)>max(1,(e-d)*.43))
            if len(occupied)<3:continue
            aa,bb=int(occupied[0]),int(occupied[-1])+1
            here=flag
            if left>0:here&=~LEFT
            if right<len(u):here&=~RIGHT
            if len(indices)>2:
                if n>0:here|=LEFT|ATTACHED
                if n+2<len(indices):here|=RIGHT|ATTACHED
            if here&LEFT:aa=0
            if here&RIGHT:bb=nx
            z0=0 if here&LEFT else .22
            z1=0 if here&RIGHT else .22
            length=(bb-aa)*step-z0-z1
            depth=(e-d)*dy-.26
            use1=use
            if min(length,depth)<1.93 or length*depth<13.:continue
            loc=(i+(aa+bb)*.5)*step-l/2+(z0-z1)*.5
            offset=(d+e)*.5*dy-w/2
            if use==0 and (depth>15 or length>24) and len(indices)==2 and k not in (4,5,9,10):
                use1=3 if urban else 1
            if use==0 and (length<3.25 or depth<3.52):use1=5
            yield Bay(x+loc*c-offset*s,y+loc*s+offset*c,r,length,depth,use1,here,fam,tags)
            # Return an independent rear/side extension at real offsets.
            # No extra door on an extension, no implied extra property.
            if k in (12,13,14)or area<64:continue
            for sub,start in ((area0[:d,:],0),(area0[e:,:],e)):
                if sub.shape[0]*dy<2.34 or cv2.countNonZero(sub)*step*dy<11:continue
                gi,gj,gw,gh=cv2.boundingRect(sub)
                if gw*step<2.5 or gh*dy<2.25:continue
                ratio=cv2.countNonZero(sub)/(gw*gh)
                if ratio<.47:continue
                loc=(i+gi+gw*.5)*step-l/2;offset=(start+gj+gh*.5)*dy-w/2
                ex=gw*step*sqrt(ratio)-.24;ey=gh*dy-.15
                if ex*ey<10 or min(ex,ey)<1.8:continue
                count['wings']+=1
                yield Bay(x+loc*c-offset*s,y+loc*s+offset*c,r if ex>=ey else normal(r+pi/2),max(ex,ey),min(ex,ey),5,flag&OSM|FITTED|ANNEX,fam,tags)
