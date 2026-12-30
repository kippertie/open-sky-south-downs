"""GB flows by road number and nearby 2025 count points, and sampled local
distributions on minor roads. The data here predict a typical scene, not the
actual momentary road conditions. OSM is used for layout and restrictions.
"""
from routes import C,base,surveys,sys
import sliproads,minorroads
from pathlib import Path
import numpy as np, json,time
from scipy.spatial import cKDTree
from scipy.ndimage import gaussian_filter

# DfT road categories. The API calls unclassified and C road samples MCU.
def counts():
    d=np.load(C/'dft.npz')
    t=d['counts'].copy();t[t[:,4]==4,4]=3
    return t
def noise(x):
    x=x.astype('u4',copy=True)
    x^=x>>16;x*=np.uint32(0x7feb352d);x^=x>>15;x*=np.uint32(0x846ca68b);x^=x>>16
    return (x>>8).astype('f4')*(1./16777216.)
def settlement(sites,m):
    # Built-up context at two scales, from habitation streets, foot pavements
    # and the presence of lighting. Count spatial support rather than treating
    # motorway lighting alone as evidence of a nearby population.
    x=np.floor((sites['x']-64000)*.002).astype(int)
    y=np.floor((sites['y']+4200)*.002).astype(int)
    addr=x+y*1296
    def averaged(weight,k):
        f=np.bincount(addr,weights=weight,minlength=1296*2040).reshape(2040,1296)
        return gaussian_filter(f,k).ravel()[addr]
    k=sites['kind']
    mass=averaged(1.*(k==7)+.35*((k==12)&(m['extra']&2>0))+.32*((k>=4)&(k<=7)&(m['flags']&128>0)),1.45)
    broad=averaged(k==7,7.5)
    urban=np.clip(.73*(1-np.exp(-mass/5.2))+.27*(1-np.exp(-broad/4.5)),0.,1.)
    return urban.astype('f4')
def derive(root,outer):
    start=time.time()
    s=np.load(C/'sites.npy')
    m=np.load(C/'match.npy')
    urban=settlement(s,m)
    np.save(C/'urban.npy',urban)
    print('Sample built-up support',np.percentile(urban,[5,25,50,75,95]),flush=True)
    select=np.flatnonzero(s['kind']<=8)
    t=counts()
    T=t[:,6:].astype('f8')
    # DfT publishes whole vehicles in each subcategory. Check absolute
    # rounding discrepancy before normalising a very quiet lane (min 7/day).
    assert np.max(np.abs(T[:,1:].sum(axis=1)-T[:,0]))<=3
    raw=s[select]
    p=m[select]
    xy=np.stack([raw['x'],raw['y']],axis=1).astype('f8')
    k=raw['kind']
    ref=p['ref']
    lanes=p['lanes']
    metro=urban[select]
    link=sliproads.branch(p)
    routes=surveys(root,outer)
    one=np.zeros(len(raw),bool)
    for area,route in enumerate(routes):
        j=raw['area']==area
        one[j]=route.r['one'][raw['index'][j]]!=0
    ramps=sliproads.associate(raw,p,routes,t)
    through=np.ones(len(t),bool)
    through[list(ramps)]=False
    print('Separated',len(ramps),'ramp counters',flush=True)
    roundabout=(p['flags']&64)!=0
    volume=np.zeros(len(xy),'f4')
    model=np.zeros((len(xy),6),'f4')
    source=np.zeros(len(xy),'u1')
    nearest=np.zeros(len(xy),'i4')
    offset=np.zeros(len(xy),'f4')
    # DfT's raw coordinates refer to count points on a link. Prefer the
    # matching number over a nearby parallel or crossing route. Interpolate
    # between adjacent stations with diminishing influence over distance.
    def report(i,site,mix,mode):
        if not len(i):return
        volume[i]=(T[site,0]*mix).sum(axis=1)
        model[i]=(T[site,1:]*mix[:,:,None]).sum(axis=1)/np.maximum(1,volume[i,None])
        source[i]=mode
        nearest[i]=t[site[:,0],0]
        offset[i]=np.hypot(*(xy[i]-t[site[:,0],1:3]).T)
    for group in [0,1,2]:
        sites=np.flatnonzero(through&(t[:,4]==group)&(t[:,3]>0))
        # Choose by actual OSM reference, regardless of colouring priority.
        region=np.flatnonzero((ref//10000==group+1)&(k<=6))
        ref_order=region[np.argsort(ref[region])]
        groups,positions=np.unique(ref[ref_order],return_index=True)
        for road,i in zip(groups,np.split(ref_order,positions[1:])):
            match=sites[t[sites,3]==road]
            if not len(match):continue
            at=min(3,len(match))
            dist,ix=cKDTree(t[match,1:3]).query(xy[i],k=list(range(1,at+1)))
            ok=(dist[:,0]<(24000 if group<2 else 8300))
            if not ok.any():continue
            weight=(dist[ok]+65.)**-2.12
            weight/=weight.sum(axis=1,keepdims=True)
            report(i[ok],match[ix[ok]],weight,1)
        print('Same road number',group,len(groups),'references',(source[region]==1).sum(),'of',len(region),flush=True)
    # For an unsigned link only accept a proximate site in its own class.
    # Filter by sample group first to avoid a trunk road absorbing side roads.
    unsigned_class=np.where(p['tag']==16,1,k)
    for cls,cat,radius in [(1,0,4500),(2,1,3200),(3,1,2400),(4,2,3100)]:
        subset=np.flatnonzero((unsigned_class==cls)&(source==0))
        sites=np.flatnonzero(through&(t[:,4]==cat))
        if not len(subset):continue
        dist,ix=cKDTree(t[sites,1:3]).query(xy[subset],k=[1,2,3])
        ok=dist[:,0]<radius
        weight=(dist[ok]+70.)**-2.4
        weight/=weight.sum(axis=1,keepdims=True)
        report(subset[ok],sites[ix[ok]],weight,2)
    close,point,paired,minor_stats=minorroads.match(raw,p,routes,t,one)
    report(close,point[:,None],np.ones((len(point),1)),2)
    # Locally typical daily traffic and large-vehicle mix. Broad class
    # distributions come from matched links and the nearest minor samples.
    adjacent=np.flatnonzero(t[:,4]==3)
    tree=cKDTree(t[adjacent,1:3])
    global_med=np.median(T[adjacent,0])
    # Build one prior per 2 km cell. Nearest 16 samples mix urban/rural,
    # corrected below with the immediate residential street density.
    block=((xy-[64000,-4200])//2000).astype(int)
    fp=block[:,0]+324*block[:,1]
    distinct,reverse=np.unique(fp,return_inverse=True)
    coord=np.stack([65000+2000*(distinct%324),-3200+2000*(distinct//324)],axis=1)
    dist,ix=tree.query(coord,k=16)
    sample=T[adjacent[ix]]
    local=np.clip((np.median(sample[:,:,0],axis=1)/global_med)**.36,.47,1.79)
    local=local[reverse]
    mix=sample.sum(axis=1)
    mix=mix[:,1:]/np.maximum(mix[:,0:1],1)
    fallback=source==0
    built=.5*metro+.5*np.maximum(metro,(p['flags']&128>0)*.65)
    tags=np.minimum(8,k)
    quiet=np.take([0,45000,13000,6700,2800,1360,356,250,62],tags)
    busy=np.take([0,102000,31000,18800,8900,4820,1820,810,232],tags)
    jitter=noise(p['way']+79)
    intensity=quiet+(busy-quiet)*built
    # Slow regional variation and a smaller fixed variation between streets.
    variable=np.where(k<=4,.88+.24*jitter,.78+.44*jitter)
    volume[fallback]=(intensity*variable*np.where(k<=4,1.,local**.68))[fallback]
    for j in range(4):
        use=fallback&np.where(j==0,k==1,np.where(j==1,(k==2)|(k==3),np.where(j==2,k==4,k>=5)))
        if j==3:model[use]=mix[reverse[use]]
        else:
            sample=T[t[:,4]==j]
            model[use]=sample[:,1:].sum(0)/sample[:,0].sum()
    ramp_stats=sliproads.assign(raw,p,t,ramps,volume,model,source,nearest,offset,one)
    print('Slip roads',ramp_stats,flush=True)
    volume[roundabout]=np.minimum(volume[roundabout],20200)
    volume[(p['extra']&1>0) & (k>=6)]*=.22
    volume[(p['extra']&128>0)&(k>=6)]*=.58
    volume[(p['flags']&32>0)&(k>=5)]*=.34
    # Access restrictions are checked for each path sample. An explicit
    # bus-only link gets passenger vehicles, a private drive no through traffic.
    blocked=(p['flags']&1)>0
    busway=p['extra']&4>0
    volume[blocked&~busway]=0
    volume[busway]=np.minimum(volume[busway],580.)
    volume[volume<10]=0.
    # Avoid large vehicles on side streets without mapped services or
    # explicit heavy access. The remainder goes back to cars.
    scheduled=(p['rel']&1)!=0
    model[~scheduled&(k>=4),4]*=.019
    model[~scheduled&(k>=2)&(k<=3),4]*=.54
    model[scheduled&(k>=4),4]=np.maximum(.0055,model[scheduled&(k>=4),4])
    model[(p['extra']&32)>0,4]=0.
    model[k>=6,3]*=.05
    model[k>=7,2]*=.48
    model[k>=7,3]=0.
    model[k==8,4]=0.
    model[p['flags']&2>0,2:4]=0.
    model[(p['width']>0)&(p['width']<31),2:5]=0.
    model[busway]=[0.,0.,0.,0.,1.,0.]
    model[:,0]=np.maximum(0.,1.-model[:,1:].sum(1))
    model/=np.maximum(.0001,model.sum(1)[:,None])
    assert np.isfinite(model).all()and np.isfinite(volume).all()
    area_weight=np.zeros((9,3),'i8')
    for j in range(1,9):
        a=k==j
        area_weight[j]=np.bincount(source[a],minlength=3)
        med=np.round(np.percentile(volume[a],[10,25,50,75,90])).astype(int)
        print(j,'modelled/same number/nearby',*area_weight[j],'AADT p10–90',*med,'mix',np.round(np.average(model[a],axis=0,weights=volume[a])*100,2))
    np.savez(C/'flow.npz',volume=volume,shares=model,source=source,nearest=nearest,distance=offset,minor_pairs=paired)
    # Validate the point assignment geographically separately from the
    # subsequently rounded distribution and headway capacity.
    data={i:j for j,i in enumerate(t[:,0])}
    order=np.lexsort((offset,nearest))
    subset=order[source[order]==1]
    point=nearest[subset]
    ind=subset[np.r_[True,np.diff(point)!=0]]
    i=ind[(offset[ind]<230)&~link[ind]&~roundabout[ind]&~blocked[ind]]
    real=T[[data[v]for v in nearest[i]],0]
    err=np.abs(volume[i]-real)/np.maximum(real,1)
    summary=dict(sites=len(i),samplePoints=len(volume),sameNumber=int((source==1).sum()),nearby=int((source==2).sum()),
        medPct=round(float(np.median(err)*100),2),p90Pct=round(float(np.percentile(err,90)*100),2),
        closeCount=int((err<.1).sum()),byCategory=area_weight.tolist())
    summary['branches']=ramp_stats
    summary['minor']=minor_stats
    (C/'fitting.json').write_text(json.dumps(summary))
    np.savez(C/'fit.npz',refSites=nearest[i],sample=select[i],recorded=real,estimated=volume[i],distance=offset[i],reference=ref[i],kind=k[i])
    print(summary,round(time.time()-start,1),flush=True)
if __name__=='__main__':derive(*sys.argv[1:])
