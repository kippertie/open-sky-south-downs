"""Resolve yards between pitched roofs after rotating and registering plans.
A narrow cross-band must have low measured returns and significant roofs on
both sides. Never split based on a void or a lone address point. Check after
generalisation as well, because a return wing can run across a side passage.
"""
from dataclasses import replace
from .masses import *
def gaps(t,land):
    length,width=t.l,t.w
    if length<9.2 or width<3.15:return []
    n=int(ceil(length/.235));du=length/n
    u=(np.arange(n)[:,None]+.5)*du-length*.5
    v=np.linspace(-.42,.42,max(9,int(width/.58)))*width
    c,s=cos(t.angle),sin(t.angle)
    x=t.x-land.x+u*c-v*s;y=t.y-land.y+u*s+v*c
    if x.min()<0 or y.min()<0 or x.max()>=land.side or y.max()>=land.side:return []
    h=land.grid[y.astype('i4'),x.astype('i4')]
    if np.mean(h>0)<.91:return []
    raised=np.mean(h>=14,axis=1)>.56
    below=(h>0)&(h<11)
    low=(np.mean(below,axis=1)>.61)&(np.mean(h>=16,axis=1)<.36)
    # Permit only a single isolated high pixel across a run of low samples.
    low[1:-1]|=low[:-2]&low[2:]&(np.mean(h[1:-1]<11,axis=1)>.55)
    edge=np.diff(np.r_[False,low,False].astype('i1'))
    clipped=[]
    for i,j in zip(np.flatnonzero(edge==1),np.flatnonzero(edge==-1)):
        span=(j-i)*du
        if span<(1.78 if t.meta[0]in(4,5,8,9,10)else 1.37):continue
        if raised[max(0,i-28):i].sum()*du<2.65 or raised[j:j+28].sum()*du<2.65:continue
        # Full-width valleys signal open ground. A shallow link along
        # the rear of a site must not prolong both main roof slopes.
        cut=h[i:j];q=cut.shape[1]//3
        sides=[((a>0)&(a<11)).mean()for a in (cut[:,:q],cut[:,-q:])]
        if max(sides)<.65:continue
        if np.mean((cut>0)&(cut<11))<.655:continue
        keep=np.flatnonzero((cut>=12).mean(0)>.57)
        bridge=None
        if len(keep):
            # A linked eave on one side is allowed. A high patch on
            # both sides may be a roof light or an enclosed court.
            if len(keep)>cut.shape[1]*.39 or (keep[0]<q and keep[-1]>=cut.shape[1]-q):continue
            if span<1.73 and np.mean(cut>=14)>.17:continue
            if span>=1.73 and width>=5.3 and len(keep)>=2:
                high=keep.mean()>.5*cut.shape[1]
                s=v[keep[0]]-.25 if high else v[keep[-1]]+.25
                depth=width/2-abs(s)
                if depth>=1.56 and depth<=.42*width:
                    depth=max(depth,1.76)
                    bridge=((1 if high else -1)*(width-depth)*.5,depth)
        if (i*du-(clipped[-1][1]if clipped else 0))<3.19 or length-j*du<3.19:continue
        clipped.append((i*du,j*du,bridge))
    return clipped
def divide_house(t,land):
    spans=gaps(t,land)
    if not spans:return [t]
    result=[]
    parts=list(zip([0.]+[b for a,b,_ in spans],[a for a,b,_ in spans]+[t.l]))
    main=max(range(len(parts)),key=lambda i:parts[i][1]-parts[i][0])
    for j,(a,b)in enumerate(parts):
        p=replace(t)
        if a>0:p.flags&=~LEFT
        if b<t.l:p.flags&=~RIGHT
        if not(p.flags&(LEFT|RIGHT)):p.flags&=~(LINKED|ATTACHED)
        # The extent of the split is a physical observation. Characterise
        # a small return to a known single property as a dependent wing.
        center=(a+b-t.l)*.5
        p.l=b-a;p.x+=cos(t.angle)*center;p.y+=sin(t.angle)*center
        if not(p.flags&ATTACHED)and p.use in (0,7):
            if j!=main and (p.meta[0]in(4,5,8,9,10) or p.l*p.w<23 or p.l<3.85):
                p.flags|=ANNEX
                if p.l*p.w<30:p.use=5
            else:p.family=seed(p.x,p.y)or 1
        result.append(p)
    for a,b,bridge in spans:
        if not bridge:continue
        v,depth=bridge;u=(a+b-t.l)*.5
        x=t.x+u*cos(t.angle)-v*sin(t.angle)
        y=t.y+u*sin(t.angle)+v*cos(t.angle)
        extension=replace(t,x=x,y=y,l=b-a,w=depth,use=5,flags=FITTED|ANNEX|(t.flags&OSM))
        result.append(extension)
    return result
def resolve(values,surface,count,owner=None):
    if surface.grid is None:
        open_detached(values,count)
        return values
    # Vector rejection avoids invoking the fine resample for all houses.
    # This stage also catches returned wings before final party-wall joins.
    groups=[t for t in values if t.use in (0,1,3,7) and not (t.flags&ANNEX)
            and 9.2<=t.l<55 and 3.15<t.w<17.5 and t.meta[0]not in (8,11,12,13,14,15,16,17,18)]
    result={}
    for i in range(0,len(groups),6144):
        items=groups[i:i+6144]
        x,y,r,l,w=np.array([(p.x,p.y,p.angle,p.l,p.w)for p in items]).T
        c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
        u=l[:,None,None]*np.linspace(-.42,.42,33)[None,:,None]
        v=w[:,None,None]*np.linspace(-.34,.34,5)[None,None,:]
        e=x[:,None,None]+c*u-s*v-surface.x
        n=y[:,None,None]+s*u+c*v-surface.y
        rows=surface.grid[n.astype('i4').clip(0,surface.side-1),e.astype('i4').clip(0,surface.side-1)]
        weak=np.sum((rows>0)&(rows<11),axis=2)>=3
        filter_=np.flatnonzero((weak[:,1:-1].sum(axis=1)>=1)&((rows>=15).mean((1,2))>.31))
        for k in filter_:
            t=items[k]
            group=divide_house(t,surface)
            if len(group)>1:
                if owner is not None:
                    for p in group:owner[id(p)]=owner[id(t)]
                result[id(t)]=group
                wings=sum(bool(p.flags&ANNEX)and p.use==5 for p in group)
                count['recessed_links']+=wings
                count['open_passages']+=len(group)-1-wings
    if result:values=[p for t in values for p in result.get(id(t),(t,))]
    open_ends(values,surface,count,owner)
    open_detached(values,count)
    return values

def open_ends(items,land,count,owner=None):
    """Check adjoining gables in pairs before aligning their ridges.

    A gap crossing the end of a plan has no second roof *inside* that
    plan. The individual-house test must reject it. Sample both roofs in
    one smaller window here. Include the assembly halo at tile boundaries.
    """
    if land.grid is None:return
    from scipy.spatial import cKDTree
    from .reconcile import adjust
    group=[q for q in items if q.use in (0,7) and not q.flags&ANNEX
           and 3.18<=q.l<=45 and 3.05<=q.w<=19. and q.meta[0]!=8]
    n=len(group)
    if n<2:return
    for t in group:
        if (t.flags&ATTACHED)and not(t.flags&(LEFT|RIGHT)):
            t.flags&=~(ATTACHED|LINKED)
    x,y,l,w,t=np.array([(v.x,v.y,v.l,v.w,v.angle)for v in group]).T
    units=np.column_stack([np.cos(t),np.sin(t)])
    p=np.column_stack([x-land.x,y-land.y])
    ends=np.vstack([p-.5*l[:,None]*units,p+.5*l[:,None]*units])
    left,right=cKDTree(ends).query_pairs(4.,output_type='ndarray').T
    if not len(left):return
    a=left%n;b=right%n
    f=units[a]*np.where(left<n,-1.,1.)[:,None]
    g=units[b]*np.where(right<n,-1.,1.)[:,None]
    stem=f-g;stem/=np.maximum(.1,np.linalg.norm(stem,axis=1))[:,None]
    perp=np.column_stack([-stem[:,1],stem[:,0]])
    delta=ends[right]-ends[left]
    along=(delta*stem).sum(1)
    side=(delta*perp).sum(1)
    # Use only the shared central part of both gables, even when the
    # rear garden extension on one property makes its plan much deeper.
    lo=np.maximum(-.5*w[a],side-.5*w[b])
    hi=np.minimum(.5*w[a],side+.5*w[b])
    match=(a!=b)&((f*g).sum(1)<-.976)&(along>-.98)&(along<1.34)
    match&=(hi-lo>=3.)&((hi-lo)>.605*np.minimum(w[a],w[b]))
    select=np.flatnonzero(match)
    # Each opposite end keeps the same world position when one end is
    # shortened. Commit the largest supported trim per end only once.
    clips={};bridges=[]
    for start in range(0,len(select),3072):
        k=select[start:start+3072]
        centre=ends[left[k]]+stem[k]*.5*along[k,None]+perp[k]*.5*(hi[k,None]+lo[k,None])
        ticks=np.arange(-20,21)*.225
        depth=(hi[k]-lo[k])[:,None,None]*np.linspace(-.386,.386,11)
        def coord(d):
            z=centre[:,d,None,None]+ticks[None,:,None]*stem[k,d,None,None]+depth*perp[k,d,None,None]
            return z.astype('i4').clip(0,land.side-1)
        h=land.grid[coord(1),coord(0)]
        valid=(h>0).mean((1,2))>.94
        low=((h>0)&(h<11)).sum(2)>=8
        roof=(h>=15).sum(2)>=7
        flanks=(roof[:,:17].sum(1)>=6)&(roof[:,-17:].sum(1)>=6)
        # Reject a short dip at the end of just one side. A single
        # gridded metre or tiny diagonal streak is not reliable evidence.
        thin=((h>0)&(h<12)).sum(2)>=7
        low[:,1:-1]|=low[:,:-2]&low[:,2:]&thin[:,1:-1]
        # A strip of lower roof at the back of two houses can obscure
        # as many as four of the beams. Recheck on a finer grid below.
        ready=valid&flanks&thin[:,15:26].any(1)&(thin.sum(1)>=6)
        for idx in np.flatnonzero(ready):
            j=k[idx];ia=a[j];ib=b[j];la=left[j];lb=right[j]
            first,second=group[ia],group[ib]
            mapped=bool(first.flags&second.flags&LINKED)
            stated=(first.meta[0] in (6,7) or second.meta[0] in (6,7))
            claim=mapped or stated
            profile=low[idx]
            if not claim:
                # The same series of open beams can extend past both
                # gables. Restrict the relaxed threshold to one-sided
                # residuals. A low region between two high outer flanks
                # may instead be an internal courtyard.
                sidefree=((h[idx]>0)&(h[idx]<11))
                weak=(sidefree[:,:7].sum(1)>=6)|(sidefree[:,4:].sum(1)>=6)
                profile=profile|(thin[idx]&weak)
            changes=np.diff(np.r_[False,profile,False].astype('i1'))
            spans=[(q-p,p,q)for p,q in zip(np.flatnonzero(changes==1),np.flatnonzero(changes==-1))
                    if 1<p<26 and 15<q<len(ticks)-1]
            if not spans:continue
            width,p0,p1=max(spans)
            if roof[idx,:p0].sum()<6 or roof[idx,p1:].sum()<6:continue
            area=h[idx,p0:p1]
            empty=((area>0)&(area<11)).mean()
            # Individually drawn shared boundaries are strong evidence.
            # Require more than two metres to override one in the survey.
            threshold=2.11 if claim else 1.49
            if width*.225<threshold:
                if claim or width<6 or empty<.87:continue
            # Reject voids regardless of any mapped use. Test the full
            # depth again at 20 cm intervals when the cross section is
            # ragged or includes a rear return.
            bridge=None
            if empty<(.83 if claim else .755) or np.mean(area>=16)>.165:
                if claim or width<8:continue
                diag=link_profile(land,centre[idx],stem[j],perp[j],hi[j]-lo[j],ticks[p0:p1])
                if not diag:continue
                bridge=diag
            elif empty<.948 and not claim and width>=8:
                bridge=link_profile(land,centre[idx],stem[j],perp[j],hi[j]-lo[j],ticks[p0:p1])
            # There must be room to preserve two proper houses. Don't
            # trim openings that would leave a post-like false fragment.
            x1=ticks[p0]-.108;x2=ticks[p1-1]+.108
            ca=max(0.,-.5*along[j]-x1)
            cb=max(0.,x2-.5*along[j])
            if max(ca/l[ia],cb/l[ib])>.406 or min(l[ia]-ca,l[ib]-cb)<3.14:continue
            space=along[j]+ca+cb
            if space<1.31:continue
            if bridge and space>=1.72:
                shift,breadth=bridge
                # Only join the measured edge. Keep other openings
                # underneath two genuinely independent roof pitches.
                mid=centre[idx]+.5*(cb-ca)*stem[j]+shift*perp[j]
                theta=atan2(stem[j,1],stem[j,0])
                if breadth>space:
                    space,breadth=breadth,space
                    theta=normal(theta+pi*.5)
                annex=replace(first,x=mid[0]+land.x,y=mid[1]+land.y,angle=theta,l=space,w=breadth,
                              use=5,flags=FITTED|ANNEX|(first.flags&OSM),meta=(0,0,0,0,0,first.meta[5],0))
                bridges.append((ia,ib,annex))
            for f,z in ((la,ca),(lb,cb)):
                side_=int(f>=n);u=clips.setdefault(int(f%n),[-1.,-1.])
                u[side_]=max(u[side_],z)
            count['joint_confirmed']+=1
            if mapped:count['joint_mapped']+=1
    changed=set()
    for k,(a0,b0) in clips.items():
        h=group[k]
        a1=max(0.,a0);b1=max(0.,b0)
        if h.l-a1-b1<3.14:continue
        if a0>=0.:h.flags&=~LEFT
        if b0>=0.:h.flags&=~RIGHT
        adjust(h,a1,b1,0,0)
        if not(h.flags&(LEFT|RIGHT)):
            h.flags&=~(ATTACHED|LINKED)
            h.family=seed(h.x,h.y)or 1
        count['joint_adjusted']+=1
        changed.add(k)
    for ia,ib,t in bridges:
        if ia not in changed or ib not in changed:continue
        if owner is not None:owner[id(t)]=owner[id(group[ia])]
        items.append(t)
        count['joint_return']+=1

def link_profile(land,centre,along,across,depth,ticks):
    """Return the position and depth of a short link at one edge only.
    Deliberately do not fill a hole in the survey or bisect a courtyard.
    """
    n=max(19,int(ceil(depth/.20)))
    step=depth/n
    v=(np.arange(n)+.5)*step-.5*depth
    v0=centre[None,None,:]+ticks[:,None,None]*along+v[None,:,None]*across
    a,b=v0.astype('i4').clip(0,land.side-1).transpose(2,0,1)
    h=land.grid[b,a]
    if (h==0).mean()>.02:return None
    raised=np.flatnonzero((h>=11).mean(0)>.64)
    if not len(raised):return None
    left,right=raised[0],raised[-1]+1
    if left>.12*n and right<.88*n:return None
    negative=left<n-right
    count=right if negative else n-left
    if count>.425*n or count*step<1.43 or len(raised)<.68*count:return None
    open_=h[:,count:] if negative else h[:,:-count]
    if ((open_>0)&(open_<11)).mean()<.842:return None
    span=max(1.72,count*step)
    return (.5*(depth-span)*(-1 if negative else 1),span)

def open_detached(items,count):
    """Keep eaves on distinct free-standing footprints from touching.
    A coincident mapped wall, an attached row or a measured extension
    takes precedence over the detached tag alone. Limit the allowance to
    a few decimetres. Hold the opposite end of every roof fixed.
    """
    from scipy.spatial import cKDTree
    from .reconcile import adjust
    if not any(t.meta[0]==5 for t in items):return
    homes=[t for t in items if t.use in (0,7) and t.l>=3.13 and t.w>=3.1
           and not t.flags&ANNEX and t.l*t.w<475.]
    n=len(homes)
    if n<2:return
    x,y,l,w,r,k,f=np.array([(t.x,t.y,t.l,t.w,t.angle,t.meta[0],t.flags) for t in homes]).T
    flags=f.astype('u1')
    i=np.flatnonzero((k==5)&((flags&(LEFT|RIGHT|ATTACHED))==0))
    if not len(i):return
    # Use both pairs of edges. A measured cross-ridge is independent
    # of which wall actually faces the adjacent property.
    u=np.column_stack((np.cos(r),np.sin(r)))
    v=np.column_stack((-u[:,1],u[:,0]))
    direction=np.vstack((-u,u,-v,v))
    length=np.r_[l,l,w,w]
    span=np.r_[w,w,l,l]
    centre=np.tile(np.column_stack((x,y)),(4,1))+.5*length[:,None]*direction
    sel=(i[:,None]+np.arange(4)[None,:]*n).ravel()
    near=cKDTree(centre[sel]).sparse_distance_matrix(cKDTree(centre),4.5,output_type='coo_matrix')
    a,b=sel[near.row],near.col
    if not len(a):return
    ia,ib=a%n,b%n
    delta=centre[b]-centre[a]
    cosine=(direction[a]*direction[b]).sum(1)
    axis=direction[a]-direction[b]
    axis/=np.maximum(.1,np.linalg.norm(axis,axis=1))[:,None]
    opening=(delta*axis).sum(1)
    offsets=abs(delta[:,0]*axis[:,1]-delta[:,1]*axis[:,0])
    occupied=np.minimum(np.minimum(span[a],span[b]),.5*(span[a]+span[b])-offsets)
    good=(ia!=ib)&(cosine<-.985)&(opening>-.83)&(opening<.843)&(occupied>2.73)
    good&=(k[ib]!=5)|(a<b)|((flags[ib]&ATTACHED)>0)
    # No deliberately fitted party wall can be shortened. Even a pair
    # tagged as detached may meet at its kitchen or a shared garage.
    good&=(((flags[ib]&np.choose(b//n,[LEFT,RIGHT,0,0]))==0)
           &((flags[ib]&ATTACHED)==0))
    edits={}
    for at in np.flatnonzero(good):
        req=min(1.17,.92+.21*min(1.,abs(cosine[at]+1.)*140))-opening[at]
        share=.5 if k[ib[at]]==5 else .72
        for i,frac in ((a[at],share),(b[at],1.-share)):
            limit=min(.585,(length[i]-3.04)*.48)
            trim=min(limit,frac*req)
            if trim<.035:continue
            d=edits.setdefault(i%n,[0.]*4);j=i//n
            d[j]=max(d[j],trim)
    for i,d in edits.items():
        adjust(homes[i],*d)
        count['detached_eaves']+=1

