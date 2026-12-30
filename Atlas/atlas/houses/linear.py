"""Inspect whole long alignments, including untagged wings that look like
another house, in the actual packed scene. Rank by line length and sparse
surroundings. Scores are a review order, not a classifier for cutting roofs.
"""
from .rowscan import *
from collections import defaultdict
from ..terrain import SRC
from math import atan2
def rows(file):
    x,y,p,t=plans(file);n=len(t)
    if not n:return Counter(),[]
    a=t['f2']*.0001;l=t['f3']*.01;w=t['f4']*.01
    flags=t['f6'];k=t['f13'];plate=t['f7']*.1;rise=t['f8']*.1
    dense=cKDTree(p).query_ball_point(p,150.,return_length=True)
    unit=np.column_stack([np.cos(a),np.sin(a)])
    e=np.vstack([p-.5*l[:,None]*unit,p+.5*l[:,None]*unit])
    left,right=cKDTree(e).query_pairs(4.65,output_type='ndarray').T
    i=left%n;j=right%n
    u=unit[i]*np.where(left<n,-1,1)[:,None]
    v=unit[j]*np.where(right<n,-1,1)[:,None]
    axis=u-v;axis/=np.maximum(.1,np.linalg.norm(axis,axis=1))[:,None]
    normal=np.column_stack([-axis[:,1],axis[:,0]])
    diff=e[right]-e[left]
    along=(diff*axis).sum(1);across=np.abs((diff*normal).sum(1))
    yes=(i!=j)&((u*v).sum(1)<-.984)&(along>=-1.41)&(along<1.77)&(across<.458*np.minimum(w[i],w[j]))
    declared=((flags[i]&np.where(left<n,LEFT,RIGHT))!=0)&((flags[j]&np.where(right<n,LEFT,RIGHT))!=0)
    conn=coo_matrix((np.ones(int(yes.sum()),'u1'),(i[yes],j[yes])),shape=(n,n))
    components,ids=connected_components(conn,directed=False)
    counts=np.bincount(ids)
    length=np.bincount(ids,weights=l)
    avg_d=np.bincount(ids,weights=dense)/counts
    by_d=np.digitize(avg_d,[33,98])
    # A registered apartment block can be a single long building. Review
    # long multi-part examples first, but separately count single volumes.
    tally=Counter();large=(length>=24)&(counts>=3)
    for b,label in enumerate(('sparse','intermediate','town')):
        m=by_d==b;z=large&m
        for key,keep in [('alignments',z),('6+',m&(counts>=6)),('10+',m&(counts>=10)),
            ('single24',m&(counts==1)&(length>24)),('single32',m&(counts==1)&(length>32)),
            ('pairs',m&(counts==2)),('all',m),('masses',m[ids])]:
            tally[label+'/'+key]=int(np.sum(keep))
    keep=large&(avg_d<61)
    if not keep.any():return tally,[]
    by=defaultdict(list);links=defaultdict(list)
    for h in np.flatnonzero(keep[ids]):by[ids[h]].append(int(h))
    for h in np.flatnonzero(yes&keep[ids[i]]):
        links[ids[i[h]]].append((float(along[h]),bool(declared[h])))
    examples=[]
    for z,group in by.items():
        sel=np.array(group)
        q=p[sel];m=q.mean(0);co=q-m
        a1=unit[sel[0]];b1=[-a1[1],a1[0]]
        d=np.ptp(co@b1)
        if d>6.3:continue
        span=float(np.max(co@a1+l[sel]*.5)-np.min(co@a1-l[sel]*.5))
        allk=k[sel];pair=links[z]
        kind=int(np.count_nonzero((allk==6)|(allk==7)))
        touch=sum(g<.36 for g,_ in pair)
        linked=sum(known for _,known in pair)
        weak=sum(g<.36 and not b for g,b in pair)
        mapped=int(np.count_nonzero(flags[sel]&LINKED))
        flat=int(np.count_nonzero((plate[sel]>0)&(rise[sel]<.43)))
        heights=np.ptp(plate[sel]+rise[sel])
        facing=int(np.count_nonzero(t['f9'][sel]))
        if touch>1:tally['linear_touch']+=1
        if mapped==0 and not kind:tally['unmarked']+=1
        if weak:tally['weak']+=1
        if flat==len(sel):tally['flat']+=1
        # Long unvarying alignments with less shared-wall evidence,
        # and homes with small gardens in countryside come first.
        rank=(min(113,span)**.72)*(1.14+min(2,weak)*.28)/(1+avg_d[z]*.05)*(.71+touch/len(sel))
        rank*=1. if kind+mapped==0 else .61
        rank*=1.18 if heights<=.4 else 1.
        examples.append(dict(x=round(m[0],1),y=round(m[1],1),r=round(float(a[sel[0]]),3),span=round(span,2),
            count=len(sel),density=round(float(avg_d[z]),1),width=round(float(np.median(w[sel])),2),
            kind=kind,attached=linked,mapped=mapped,weak=weak,touch=touch,flat=flat,facings=facing,
            heightSpread=round(float(heights),2),score=round(float(rank),2),tile=file.stem))
    return tally,examples
def main():
    p=argparse.ArgumentParser()
    p.add_argument('--trial',action='store_true');p.add_argument('--name',default='linear')
    p.add_argument('--jobs',type=int,default=3);p.add_argument('--only',nargs='*')
    a=p.parse_args()
    home=ROOT/('stage' if a.trial else 'pack')/'Houses'
    files=[p for p in sorted(home.glob('*.roof')) if not a.only or p.stem in a.only]
    stats=Counter();ex=[]
    with ProcessPoolExecutor(a.jobs)as pool:
        for i,(t,c)in enumerate(pool.map(rows,files,chunksize=6),1):
            stats.update(t);ex+=c
            if i%300==0:stamp('evaluated',i,len(ex))
    ex.sort(key=lambda q:-q['score'])
    print(stats,len(ex),flush=True)
    write(ROOT/'logs'/(a.name+'.json'),json.dumps(dict(counts=stats,examples=ex),separators=(',',':')).encode())
if __name__=='__main__':main()
