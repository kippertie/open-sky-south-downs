"""Find cottages along the edge of a yard or behind a High Street.
One L, E or courtyard on a general-purpose map may describe a whole
group of premises. Trace the front block across it. Extract individual
rear returns afterwards so a whole street never inherits their depth.
"""
import cv2,numpy as np
from math import cos,sin,pi
from .masses import sample,Bay,seed,normal,limit,ATTACHED,LEFT,RIGHT,ANNEX,OSM,FITTED,units
def bands(u,v,l,w,pts,cover):
    if l<12 or w<4:return
    da=l/len(u);db=w/len(v)
    # Debounce address clusters on offices, shops and blocks of flats.
    if len(pts)>max(48,l*w/10.):return
    stations=np.array(pts)
    for mid in np.unique(np.rint(stations[:,1]/2)*2):
        line=np.abs(stations[:,1]-mid)<=3.45
        if np.count_nonzero(line)<2:continue
        q=stations[line];x=q[:,0];y=q[:,1]
        lo,hi=x.min(),x.max()
        if hi-lo<5.08:continue
        front=units(q,hi-lo+6.7,12,1) if abs(hi+lo)<2 else units(q-[(hi+lo)/2,0],hi-lo+6.7,12,1)
        if not front:continue
        if abs(hi+lo)>=2:front=[v+(hi+lo)/2 for v in front]
        if len(front)==2 and hi-lo>13.5:continue
        if max(np.diff(front))>17.5:continue
        j=int(np.clip(np.round((np.median(y)+w/2)/db),0,len(v)-1))
        # For each candidate frontage find the contiguous depth with
        # most roof support, starting at the central line of premises.
        i=max(0,int((lo+l/2)/da)-3);end=min(len(u),int((hi+l/2)/da)+4)
        shp=cover[:,i:end]
        occ=shp.mean(1)
        if len(occ)==0 or occ.max()<.61:continue
        strong=np.where(occ>=max(.53,occ.max()*.66))[0]
        target=strong[np.argmin(np.abs(strong-j))]
        if abs(target-j)*db>3.2:continue
        left=target;right=target+1
        while left>0 and occ[left-1]>.47:left-=1
        while right<len(v)and occ[right]>.47:right+=1
        if not 4.5<=(right-left)*db<=18.2:continue
        # Extend out to the gables but stop at a lane or an unrecorded
        # end of a much longer block.
        line=cover[left:right].mean(0)
        lo0,hi0=i,end
        while i>0 and line[i-1]>.47 and (lo0-i)*da<7.25:i-=1
        while end<len(u)and line[end]>.47 and (end-hi0)*da<7.25:end+=1
        if line[i:end].mean()<.7 or (end-i)*da<8:continue
        housing=(end-i)*(right-left)*da*db
        if housing/len(front)>210:continue
        yield (len(front)*3+(hi-lo)*.18+line[i:end].mean()*4-
               .38*float(np.std(y))-.08*max(0,(right-left)*db-12)),(i,end,left,right,front)
def cluster(g,x,y,l,w,r,pts,tags,flag,fam,surface,count):
    if max(w,l)>158 or min(w,l)>70 or len(pts)>90:return
    u,v,mask,gaps,empty=sample(g,x,y,l,w,r,surface)
    if empty:return
    options=[(s,0,p)for s,p in bands(u,v,l,w,pts,mask)]
    options.extend((s,1,p)for s,p in bands(v,-u[::-1],w,l,[(b,-a)for a,b in pts],mask.T[::-1]))
    if not options:return
    val,side,(a,b,c,d,row)=max(options,key=lambda t:t[0])
    if side:
        mask=np.ascontiguousarray(mask.T[::-1])
        u,v=v,-u[::-1];l,w=w,l;r=normal(r+pi/2)
        pts=[(b,-a)for a,b in pts]
    da=l/len(u);db=w/len(v)
    cs=cos(r);sn=sin(r)
    splits=[a]
    for first,last in zip(row,row[1:]):
        i=round((.5*(first+last)+l/2)/da)
        if (i-splits[-1])*da<3.18 or (b-i)*da<3.18:continue
        splits.append(i)
    if len(splits)<2:return
    splits.append(b)
    baseflag=flag&OSM|FITTED
    frontage=[]
    for j,(i,k)in enumerate(zip(splits,splits[1:])):
        block=mask[:,i:k]
        depth=block.mean(1)
        core=depth[c:d]
        ids=np.flatnonzero(core>.5)
        if len(ids)<5:continue
        lo,hi=c+ids[0],c+ids[-1]+1
        while lo>0 and depth[lo-1]>.67 and (c-lo)*db<2.3:lo-=1
        while hi<len(v) and depth[hi]>.67 and (hi-d)*db<2.3:hi+=1
        # Test the cross-section at the boundary. A real alley must
        # interrupt the entire bay; a shallow recess simply steps the eave.
        idu=np.flatnonzero(block[lo:hi].mean(0)>.41)
        if len(idu)<4:continue
        j0,j1=i+idu[0],i+idu[-1]+1
        if (j0-i)*da<1.26 and j>0:j0=i
        if (k-j1)*da<1.26 and k!=b:j1=k
        length=(j1-j0)*da;breadth=(hi-lo)*db
        if min(length,breadth)<2.8 or length*breadth<17.6:continue
        frontage.append([j0,j1,lo,hi,baseflag])
    if len(frontage)<2:return
    # Decide both sides of the same seam against the original mask.
    # Cutting out the first house here would erase its neighbour's
    # evidence of a shared wall. A rejected sliver has no neighbour.
    for p,q in zip(frontage,frontage[1:]):
        i=p[1]
        if i!=q[0]:continue
        start=max(p[2],q[2]);end=min(p[3],q[3])
        if (end-start)*db<2.28:continue
        through=(mask[start:end,i-1]&mask[start:end,i]).sum()*db
        if through<max(2.17,.345*min(p[3]-p[2],q[3]-q[2])*db):continue
        p[4]|=RIGHT|ATTACHED;q[4]|=LEFT|ATTACHED
    for j,(j0,j1,lo,hi,label)in enumerate(frontage):
        left=.29 if j and not label&LEFT else 0.
        right=.29 if j+1<len(frontage)and not label&RIGHT else 0.
        u0=(j0+j1)*.5*da-l/2+.5*(left-right);v0=(lo+hi)*.5*db-w/2
        length=(j1-j0)*da-left-right;breadth=(hi-lo)*db
        yield Bay(x+cs*u0-sn*v0,y+sn*u0+cs*v0,r,length,breadth-.16,0,label,fam,tags)
        mask[lo:hi,j0:j1]=0
    count['courts']+=1;count['frontage_splits']+=len(frontage)-1
    yield from remnants(mask,l,w,da,db,x,y,r,pts,tags,baseflag,fam,count)
def remnants(mask,l,w,da,db,x,y,r,pts,tags,baseflag,fam,count):
    cs=cos(r);sn=sin(r)
    # Residual real wings and neighbouring outbuildings. Fit the main
    # rectangle of each component and use remaining returns as outshots.
    for step in range(3):
        old=int(mask.sum())
        cleaned=cv2.morphologyEx(mask,cv2.MORPH_OPEN,np.ones((3,3),'u1'))
        n,labels,stats,centres=cv2.connectedComponentsWithStats(cleaned,connectivity=4)
        for j,(i,k,nx,ny,size)in enumerate(stats[1:],1):
            if size*da*db<13 or min(nx*da,ny*db)<2.17:continue
            sec=labels[k:k+ny,i:i+nx]==j
            axes=[(sec.sum(1),nx,sec.sum(0),ny),(sec.sum(0),ny,sec.sum(1),nx)]
            # Largest coherent horizontal or vertical band.
            attempts=[]
            for turn,(line,m,other,t)in enumerate(axes):
                ids=np.flatnonzero(line>=max(.42*m,.73*line.max()))
                if not len(ids):continue
                for sub in np.split(ids,np.where(np.diff(ids)>1)[0]+1):
                    if len(sub)<3:continue
                    e,f=int(sub[0]),int(sub[-1]+1)
                    zone=(sec.T if turn else sec)[e:f]
                    ind=np.flatnonzero(zone.mean(0)>.46)
                    if len(ind)<3:continue
                    lo,hi=ind[0],ind[-1]+1
                    occ=int(zone[:,lo:hi].sum())
                    fill=occ/((f-e)*(hi-lo))
                    if fill>=.59:attempts.append((occ*fill,(e,f,lo,hi) if turn else (lo,hi,e,f)))
            if not attempts:continue
            _,(a0,b0,c0,d0)=max(attempts,key=lambda pair:pair[0])
            a0+=i;b0+=i;c0+=k;d0+=k
            mask[c0:d0,a0:b0]=0
            L=(b0-a0)*da-.14;W=(d0-c0)*db-.14
            if min(L,W)<2 or L*W<12:continue
            u0=(a0+b0)*da*.5-l/2;v0=(c0+d0)*db*.5-w/2
            here=any(abs(px-u0)<=L*.5+.61 and abs(py-v0)<=W*.5+.61 for px,py in pts)
            domestic=here and min(L,W)>=3.8 and L*W>32 and L*W<345
            use=0 if domestic else 5 if L*W<108 or min(L,W)<4 else 3
            label=baseflag|(ANNEX if use==5 else 0)
            count['wings']+=1
            yield Bay(x+cs*u0-sn*v0,y+sn*u0+cs*v0,r if L>=W else normal(r+pi/2),max(L,W),min(L,W),use,label,fam,tags)
        if old==int(mask.sum()):break
