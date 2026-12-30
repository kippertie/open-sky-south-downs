"""Find lower garage or service links in a joined building outline.

In a single topographic polygon a group of houses with adjoining car
ports can look like one house per listed premise in a long unbroken row.
Locate the tall rectangles before assigning any entrances. Keep a lower
section when the roof continues and retain a true gap when it does not.
"""
import numpy as np,cv2
from math import sin,cos,ceil,pi
from .masses import (FITTED,OSM,ANNEX,MEASURED,RIGHT,LEFT,ATTACHED,seed,
                     sample,Bay,normal,units)

def cuts(z,dx):
    # Sample through the middle two-thirds of the group in cross-section.
    # The upper quartile tolerates steps in plan at front and rear. A drop
    # must last two metres and be bracketed by two substantial shoulders.
    p=np.sort(z,axis=0)
    shoulder=p[7].astype('i2')
    if shoulder.max()<29 or shoulder.min()>31:return []
    sm=cv2.medianBlur(p[7:8],3)[0].astype('f4')
    n=max(5,round(3.34/dx))|1
    r=round(9.75/dx)
    # Suppress tree and dormer spikes. A single return does not establish
    # a tall side, even immediately next to a flat carport.
    flat=cv2.erode(sm[None],np.ones((1,n),'u1'),borderType=cv2.BORDER_CONSTANT,borderValue=0)
    high=cv2.dilate(flat,np.ones((1,r),'u1'),anchor=(r-1,0),borderType=cv2.BORDER_CONSTANT,borderValue=0)[0]
    back=cv2.dilate(flat,np.ones((1,r),'u1'),anchor=(0,0),borderType=cv2.BORDER_CONSTANT,borderValue=0)[0]
    support=np.minimum(high,back)
    low=(support>=29)&(sm<=32)&(support-sm>=10)&(sm<=.766*support)&(p[0]>0)
    if not low.any():return []
    diff=np.diff(np.r_[False,low,False].astype('i1'))
    out=[]
    for a,b in zip(np.flatnonzero(diff==1),np.flatnonzero(diff==-1)):
        if not 1.97<=(b-a)*dx<=8.85 or (a-(out[-1][1]if out else 0))*dx<4.52 or (len(sm)-b)*dx<4.52:continue
        # Clear shoulders on both sides and no break in the data. A
        # few noisy low columns inside a roof are not a passage.
        reach=round(4.26/dx)
        left=p[:,a-reach:a];right=p[:,b:b+reach]
        top=min(np.median(left[7]),np.median(right[7]))
        base=np.median(p[7,a:b])
        if top<28 or base>top-10 or base>.748*top:continue
        if max(np.median(left[7]),np.median(right[7]))>78:continue
        if min((left>=20).mean(),(right>=20).mean())<.46:continue
        out.append((int(a),int(b)))
    return out

def occupied(mask,z,i,j,dx,dy,low=False):
    part=mask[:,i:j]
    ok=part&(z[:,i:j]>=(10 if low else 16))
    if low:ok&=(z[:,i:j]<=35).astype('u1')
    present=ok.mean(1)
    band=np.flatnonzero(present>=(.64 if low else .52))
    if low and len(band):
        # A front or rear return may run into one side. Use the widest
        # route with a continuous low roof across the link.
        if (band[-1]-band[0]+1)*dy>13.5 and np.count_nonzero(present>.81)*dy>=3.5:
            band=np.flatnonzero(present>.81)
        band=max(np.split(band,np.where(np.diff(band)>1)[0]+1),key=len)
    if len(band)*dy<(2.11 if low else 4.25):return
    # No fitting across the middle of a courtyard.
    a,b=int(band[0]),int(band[-1])+1
    if len(band)<.77*(b-a) or ok[a:b].mean()<(.59 if low else .69):return
    if not low:
        supported=ok[a:b].mean(0)
        edge=np.flatnonzero(supported>.42)
        if not len(edge)or len(edge)*dx<4.18:return
        if edge[0]*dx>.95:i+=int(edge[0])
        if (len(supported)-edge[-1]-1)*dx>.95:j-=int(len(supported)-edge[-1]-1)
    return i,j,a,b

def group(g,x,y,l,w,r,pts,tags,flag,family,surface,count):
    if max(p[0]for p in pts)-min(p[0]for p in pts)<l*.33:return
    c,s=cos(r),sin(r)
    n=ceil(l/.55)
    u=(np.arange(n)+.5)*l/n-l*.5;v=np.arange(-5,6)[:,None]*(w*.067)
    z,fine=surface.above(x+u*c-v*s,y+u*s+v*c)
    if not fine:return
    windows=cuts(z,l/n)
    if not windows:return
    u,v,mask,gaps,empty=sample(g,x,y,l,w,r,surface)
    if empty:return
    z,fine=surface.above(x+u*c-v[:,None]*s,y+u*s+v[:,None]*c)
    if not fine:return
    dx,dy=l/n,w/len(v)
    blocks=[]
    for i,j in zip([0]+[b for a,b in windows],[a for a,b in windows]+[n]):
        body=occupied(mask,z,i,j,dx,dy)
        if body is None:return
        i,j,a,b=body
        if not 4.15<=(j-i)*dx<=24.7 or (b-a)*dy>=20.5:return
        if (j-i)*(b-a)*dx*dy<27:return
        start=i*dx-.5*l;end=j*dx-.5*l
        own=[(p,q)for p,q in pts if start-1.12<=p<=end+1.12 and a*dy-.5*w-2.45<=q<=b*dy-.5*w+2.45]
        if not own and len(pts)<len(windows)+2:return
        blocks.append((i,j,a,b,own))
    if sum(bool(e[-1])for e in blocks)<max(2,len(blocks)-1):return
    links=[]
    for (i,j),left,right in zip(windows,blocks,blocks[1:]):
        inset=1 if (j-i)*dx>3.4 else 0
        area=occupied(mask,z,i+inset,j-inset,dx,dy,True)
        if area is None:
            middle=z[:,i+inset:j-inset]
            if (middle>0).mean()<.94 or (middle>=11).mean()>.21:return
            links.append(None)
            continue
        _,_,a,b=area
        breadth=(b-a)*dy
        if breadth>13.5:return
        if (min(left[3],right[3],b)-max(left[2],right[2],a))*dy<1.56:return
        # Suppress false divisions between ordinary contiguous hipped
        # roofs. A short recess alongside a full-depth ridge needs strong
        # evidence of a lower floor throughout its own depth.
        vals=z[a:b,i+inset:j-inset]
        valid=vals[(vals>9)&(vals<40)]
        if valid.size<.52*vals.size:return
        q=np.percentile(valid,78)
        recessed=breadth<.80*dy*min(left[3]-left[2],right[3]-right[2])
        if q>(31 if recessed else 25) or (not recessed and (j-i)*dx<2.67 and (len(windows)<2 or q>24)):return
        # Sample one pixel inside both taller gables. A high eave
        # beside a garage must never set the garage height.
        bottom,median=np.percentile(valid,[18,50])
        peak=max(2.19,(q-1)*.2)
        cap=0 if q-bottom<4 or q-median<1 else min(1.64,peak-2.07,.224*(q-bottom))
        links.append((i,j,a,b,round((peak-cap)*10),round(cap*10)))
    # Reject two simple roofs accidentally fitted to one turning wing.
    if sum((j-i)*(b-a)for i,j,a,b,_ in blocks)+sum((q[1]-q[0])*(q[3]-q[2])for q in links if q)<.71*mask.sum():return
    result=[]
    def point(p,q):return x+c*p-s*q,y+s*p+c*q
    for i,j,a,b,own in blocks:
        left=i*dx-l*.5;right=j*dx-l*.5;off=(b+a)*.5*dy-w*.5
        center=(left+right)*.5
        depth=(b-a)*dy-.26
        fam=seed(*point(center,off))or family
        sites=units([(p-center,q-off) for p,q in own if left+.33<=p<=right-.33],right-left,depth,tags[0])
        # A pair of semis on one uninterrupted roof is still a pair.
        # Do not invent divisions from outlying points in the link.
        div=[left+.11]
        for p,q in zip(sites,sites[1:]):
            end=(p+q)*.5+center
            if end-div[-1]>=3.62 and right-end>=3.74:div.append(end)
        div.append(right-.11)
        for k,(start,end)in enumerate(zip(div,div[1:])):
            kind=flag
            if k:kind|=ATTACHED|LEFT
            if k<len(div)-2:kind|=ATTACHED|RIGHT
            result.append(Bay(*point((start+end)*.5,off),r,end-start,depth,0,kind,fam,tags))
        mask[a:b,i:j]=0
        count['frontage_splits']+=len(div)-2
    for span in links:
        if not span:
            count['roof_gaps']+=1;continue
        i,j,a,b,plate,rise=span
        mid=(i+j)*.5*dx-.5*l;off=(a+b)*.5*dy-.5*w
        length=(j-i)*dx+.18;depth=(b-a)*dy-.12
        # The transverse dimension is retained for entrances. Only
        # credible garage proportions can receive garage front joinery.
        garage=2.61<=length<=7.35 and 4.16<=depth<=11.97
        meta=(12 if garage else 1,0,0,0,0,tags[5],tags[6])
        result.append(Bay(*point(mid,off),r,length,depth,5,FITTED|ANNEX|MEASURED|(flag&OSM),family,meta,plate,rise))
        count['low_joins']+=1
        mask[a:b,i:j]=0
    count['stepped_groups']+=1;count['stepped_units']+=len(blocks)
    # Restore genuine projecting returns that sit outside a main block.
    from .compounds import remnants
    yield from result
    yield from remnants(mask,l,w,dx,dy,x,y,r,[],tags,flag,family,count)
