"""Registration, separation and exclusion for fitted roof envelopes."""
from dataclasses import replace
from .masses import *
def register(values,surface,count):
    # Small registration differences between maps and survey campaigns
    # are common. Use a broad interior profile. Keep attached ends put,
    # and never move a contemporary building onto an absent historic one.
    if surface.grid is None:return values
    answer=[]
    for k in range(0,len(values),12288):
        chunk=values[k:k+12288]
        x,y,r,l,w=np.array([(t.x,t.y,t.angle,t.l,t.w)for t in chunk],'f8').T
        c=np.cos(r)[:,None,None];s=np.sin(r)[:,None,None]
        u=l[:,None,None]*np.linspace(-.444,.444,19)[None,None,:]
        v=w[:,None,None]*np.linspace(-.421,.421,9)[None,:,None]
        x0=x[:,None,None]+u*c-v*s-surface.x;y0=y[:,None,None]+u*s+v*c-surface.y
        def test(X,Y):
            return surface.grid[Y.astype('i4').clip(0,surface.side-1),X.astype('i4').clip(0,surface.side-1)]
        z=test(x0,y0)
        f=(z>0).mean((1,2))>.92
        present=(z>=11).mean((1,2));ix=np.flatnonzero(f&(present<.915)&(present>.27)&(w<=24)&(l<=60))
        if len(ix):
            X=x0[ix];Y=y0[ix]
            best=present[ix].copy()
            dx=np.zeros(len(ix));dy=dx.copy()
            # Avoid individual random lateral shifts in terraces. Prefer
            # the incumbent position, particularly in a canopy return.
            row=np.array([chunk[i].flags&ATTACHED for i in ix])>0
            for a,b in ((0,-.86),(0,.86),(-.89,0),(.89,0),(0,-1.57),(0,1.57),(-1.64,0),(1.64,0),(-1,-1),(-1,1),(1,-1),(1,1)):
                u=c[ix]*a-s[ix]*b;v=s[ix]*a+c[ix]*b
                sample=test(X+u,Y+v)
                score=(sample>=11).mean((1,2))-.033*(a*a+b*b)**.5
                ok=score>best+.024
                if a:ok&=~row
                dx[ok]=u[ok,0,0];dy[ok]=v[ok,0,0]
                best[ok]=score[ok]
            i=np.flatnonzero((dx!=0)|(dy!=0))
            for n in i:
                t=chunk[ix[n]]
                t.x+=dx[n];t.y+=dy[n]
            count['registered']+=len(i)
            if len(i):z[ix[i]]=test(X[i]+dx[i,None,None],Y[i]+dy[i,None,None])
        # Intersect poor boundaries with the signal. Do not penalise a
        # new roof in a survey which predates it, narrow glass or a farm.
        for i in np.flatnonzero(f&(present<.97)&(present>.21)&(l>=4.8)&(w>=3.5)&(l<64)&(w<24)):
            p=chunk[i]
            if p.use in(1,2,4,6,8)or p.meta[0] in (11,14,15,16,17):continue
            tile=z[i];u=(tile>=11).mean(0);v=(tile>=11).mean(1)
            a=np.flatnonzero(u>.39);b=np.flatnonzero(v>.38)
            if len(a)<7 or len(b)<4:continue
            left=int(a[0]);right=18-int(a[-1]);lo=int(b[0]);hi=8-int(b[-1])
            # A party wall inferred from an aggregate OS block can be
            # several metres from the actual eave. An observed open end
            # takes precedence there. Leave mapped shared walls intact.
            if p.flags&ATTACHED and not (p.flags&LINKED):
                n=max(3,ceil(2.18*20.27/p.l))
                if n<8:
                    for ix,flag in ((slice(0,n),LEFT),(slice(-n,None),RIGHT)):
                        if not p.flags&flag:continue
                        z2=tile[:,ix]
                        if ((z2>0)&(z2<11)).mean()<.646 or (z2>=16).mean()>.28:continue
                        p.flags&=~flag
                        if not p.flags&(LEFT|RIGHT):p.flags&=~ATTACHED
                        if flag==LEFT:left=max(left,n)
                        else:right=max(right,n)
                        count['clear_end']+=1
            dl=0 if p.flags&LEFT else min(.26*p.l,left*p.l/20.27)
            dr=0 if p.flags&RIGHT else min(.26*p.l,right*p.l/20.27)
            db=min(.23*p.w,lo*p.w/9.5);dt=min(.23*p.w,hi*p.w/9.5)
            if p.l-dl-dr>3.03 and p.w-db-dt>2.76 and dl+dr+db+dt>.51:
                adjust(p,dl,dr,db,dt)
                count['trim']+=1
        answer+=chunk
    return answer
def adjust(t,a,b,c,d):
    du=.5*(a-b);dv=.5*(c-d)
    t.x+=cos(t.angle)*du-sin(t.angle)*dv
    t.y+=sin(t.angle)*du+cos(t.angle)*dv
    t.l-=a+b;t.w-=c+d
def priority(t):
    weight=1.2 if t.flags&OSM else .86
    if t.flags&ANNEX or t.use==5:weight*=.77
    if t.flags&ATTACHED:weight*=1.21
    if t.meta[0]>1:weight*=1.19
    return weight
def options(t,section):
    # Best exposed side to trim on either of the two envelopes.
    p=sh.get_coordinates(section)-[t.x,t.y];c=cos(t.angle);s=sin(t.angle)
    u=p[:,0]*c+p[:,1]*s;v=p[:,1]*c-p[:,0]*s
    costs=(.5*t.l+u.max(),.5*t.l-u.min(),.5*t.w+v.max(),.5*t.w-v.min())
    for j,value in enumerate(costs):
        old=t.l if j<2 else t.w
        if value<0 or value>old*.57 or old-value<max(2.03,2.85 if t.use==0 else 2.):continue
        if j<2 and (t.flags&(LEFT if j==0 else RIGHT)):continue
        fraction=value/old
        yield ((value+.03)*t.l*t.w/old*priority(t)*(1+fraction),j,float(value+.025))
def separate(items,stats):
    """A modest overhang can meet the next house. Never let a generalised
    envelope replace a detailed cottage or swallow a whole outbuilding."""
    if len(items)<2:return items
    rect=sh.polygons([p.corners()for p in items])
    area=sh.area(rect)
    i,j=sh.STRtree(rect).query(rect,predicate='intersects')
    q=(i<j);i,j=i[q],j[q]
    overlap=sh.area(sh.intersection(rect[i],rect[j]))
    k=overlap/np.minimum(area[i],area[j])
    ids=np.flatnonzero((k>.055)&(overlap>.6))
    for idx in ids[np.argsort(k[ids])[::-1]]:
        a,b=i[idx],j[idx]
        if items[a]is None or items[b]is None:continue
        cut=rect[a].intersection(rect[b])
        area0=cut.area
        if area0<.056*min(area[a],area[b]):continue
        costs=[(cost,n,j,d)for n in (a,b)for cost,j,d in options(items[n],cut)]
        loser=min((a,b),key=lambda i:area[i]*priority(items[i]))
        if costs and min(costs)[0]<area[loser]*.83*priority(items[loser]):
            _,idx,side,delta=min(costs)
            change=[0.,0.,0.,0.];change[side]=delta
            adjust(items[idx],*change)
            rect[idx]=sh.Polygon(items[idx].corners());area[idx]=rect[idx].area
            stats['separated']+=1
        elif area0>.235*min(area[a],area[b]):
            # Remove a duplicate or a smaller, deeply embedded feature.
            items[loser]=None;stats['embedded']+=1
    return [t for t in items if t is not None]
