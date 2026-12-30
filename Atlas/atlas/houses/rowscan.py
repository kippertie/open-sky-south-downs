"""Check joins between individual plans after serialisation.

This diagnostic counts visual groups of likely domestic plans, not dwellings
or occupancy. Density bands are local context proxies, not the government's
urban/rural definition. An attached garage is not a terraced house. Exclude
room wings, commercial plans and unknown tiny buildings. Omit margin homes
when tabulating groups to avoid truncating rows at 12 km boundaries.
"""
import numpy as np
import json,argparse,os
from pathlib import Path
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from .pack import ROOT,header
from .masses import ANNEX,ATTACHED,MEASURED,LEFT,RIGHT,LINKED
from .relief import Surface
from ..terrain import stamp, write
layout=np.dtype('u2,u2,i2,u2,u2,u1,u1,u1,u1,u1,u1,u1,u2,u1')
assert layout.itemsize==20
def plans(file):
    raw=file.read_bytes()
    a,x,y,*pages=header.unpack_from(raw)
    assert a==b'OSHOME01' and len(raw)==header.size+sum(pages)
    q=np.frombuffer(raw,layout,offset=header.size)
    k=np.repeat(np.arange(400),np.array(pages)//20)
    keep=((q['f5']==0)|(q['f5']==7))&((q['f6']&ANNEX)==0)&(q['f3']>=292)&(q['f4']>=315)
    keep&=(q['f13']>=2)|(q['f3'].astype('i4')*q['f4']>=290000)
    k=k[keep];q=q[keep]
    p=np.column_stack([x+600*(k%20)+.01*q['f0'],y+600*(k//20)+.01*q['f1']])
    return x,y,p,q
def groups(n,i,j,valid):
    idx=connected_components(coo_matrix((np.ones(np.sum(valid),'u1'),(i[valid],j[valid])),shape=(n,n)),directed=False)[1]
    return np.bincount(idx)[idx]
def screen(t):
    file,measure=t
    x,y,p,q=plans(file)
    n=len(q)
    if not n:return {},[]
    r=q['f2']*.0001;l=q['f3']*.01;w=q['f4']*.01
    flags=q['f6'];k=q['f13']
    d=np.column_stack([np.cos(r),np.sin(r)])
    middle=((p>np.array([x,y])+165)&(p<np.array([x,y])+11835)).all(1)
    density=cKDTree(p).query_ball_point(p,150,return_length=True)
    # Sparse up to 4.5 plans/ha, intermediate to 13.7, denser above.
    band=np.digitize(density,[33,98])
    ends=np.vstack([p-.5*l[:,None]*d,p+.5*l[:,None]*d])
    a,b=cKDTree(ends).query_pairs(3.9,output_type='ndarray').T
    i=a%n;j=b%n
    u=d[i]*np.where(a<n,-1,1)[:,None]
    v=d[j]*np.where(b<n,-1,1)[:,None]
    axis=u-v;axis/=np.maximum(.1,np.linalg.norm(axis,axis=1))[:,None]
    normal=np.column_stack([-axis[:,1],axis[:,0]])
    diff=ends[b]-ends[a]
    along=(diff*axis).sum(1)
    across=np.abs((diff*normal).sum(1))
    yes=(i!=j)&((u*v).sum(1)<-.985)&(along>=-.88)&(along<1.46)&(across<.412*np.minimum(w[i],w[j]))
    a,b,i,j,axis,normal,along,across=(z[yes]for z in (a,b,i,j,axis,normal,along,across))
    given=((flags[i]&np.where(a<n,LEFT,RIGHT))!=0)&((flags[j]&np.where(b<n,LEFT,RIGHT))!=0)
    # For a row the overhang at the shared gable is 13 mm, for free
    # ends it is typically around 200 mm. Distinguish a tight alley.
    physical=along<=np.where(given,.15,.39)
    count=groups(n,i,j,physical)
    likely=groups(n,i,j,along<1.4)
    ledger=Counter()
    edge=(ends[a]+ends[b])*.5
    cross=np.minimum(w[i],w[j])-across
    for c,label in enumerate(('sparse','intermediate','dense')):
        here=middle&(band==c)
        link=here[i]&physical
        for name,pred in [
           ('all',here),('isolated',here&(count==1)),('pair',here&(count==2)),
           ('3-5',here&(count>2)&(count<6)),('6+',here&(count>=6)),
           ('apparent3+',here&(likely>2)),('flagged',here&((flags&ATTACHED)>0)),
           ('observed',here&((flags&(LINKED|ATTACHED))==(LINKED|ATTACHED))),('markedDetached',here&(k==5)),
           ('detachedTouch',here&(k==5)&(count>1)),('link',link),('both',link&given),
           ('explicit',link&((((flags[i]&flags[j])&LINKED)>0)|((k[i]==7)&(k[j]==7)))),
           ('disputed',link&((k[i]==5)|(k[j]==5))),('outside_short',here&(l<4.0))]:
            ledger[label+'/'+name]=int(np.sum(pred))
    cases=[]
    if isinstance(measure,dict):
        # Quicker independent check for new versions of the scenery.
        # Include apparent contacts with a detached tag, every unmarked
        # sparse contact, a reproducible sample of long rural groups,
        # plus sites which had previously triggered the broad screen.
        detached=(k[i]==5)|(k[j]==5)
        unpaired=(band[i]==0)&~given
        long=(band[i]==0)&(count[i]>=6)&(((i*709+j*31)%13)==0)
        previous=np.zeros(len(i),bool)
        if len(i) and measure.get('positions'):
            index=cKDTree(edge)
            dist,nearest=index.query(measure['positions'],distance_upper_bound=1.75)
            previous[nearest[np.isfinite(dist)]]=True
        for idx in np.flatnonzero(middle[i]&physical&(detached|unpaired|long|previous)):
            ia,ib=i[idx],j[idx]
            cases.append(dict(tile=file.stem,x=round(float(edge[idx,0]),2),y=round(float(edge[idx,1]),2),
                angle=round(float(np.arctan2(*axis[idx,::-1])),6),w=round(float(cross[idx]),2),
                d=('sparse','intermediate','dense')[band[ia]],
                group=int(count[ia]),kinds=[int(k[ia]),int(k[ib])],flags=[int(flags[ia]),int(flags[ib])],
                both=bool(given[idx]),previous=bool(previous[idx]),clearance=round(float(along[idx]),3)))
        return dict(ledger),cases
    if measure and len(i):
        land=Surface(x,y)
        if land.grid is None:return dict(ledger),cases
        for start in range(0,len(i),3072):
            sl=slice(start,start+3072)
            def mat(a):return a[sl,None,None]
            u0=np.arange(-4.25,4.26,.25)[None,:,None]
            v0=np.linspace(-.37,.37,9)[None,None,:]*mat(cross)
            def coord(col,base):
                z=mat(edge[:,col])-base+u0*mat(axis[:,col])+v0*mat(normal[:,col])
                return np.floor(z).astype('i4').clip(0,land.side-1)
            h=land.grid[coord(1,land.y),coord(0,land.x)]
            # Demand a low band across 7 of 9 samples, with a roof on
            # each side. Coarse 5m and void data never vote for a cut.
            low=((h>0)&(h<=10)).sum(2)>=7
            high=(h>=17).sum(2)>=6
            roof=(high[:,:13].sum(1)>=6)&(high[:,-13:].sum(1)>=6)
            valid=(h>0).mean((1,2))>.945
            focus=low[:,11:24].any(1)
            for c,label in enumerate(('sparse','intermediate','dense')):
                hits=valid&(band[i[sl]]==c)&middle[i[sl]]
                ledger[label+'/survey']+=int((hits&physical[sl]).sum())
                ledger[label+'/clearance']+=int(hits.sum())
            for m in np.flatnonzero(valid&focus&roof):
                idx=start+m
                if not middle[i[idx]]:continue
                cut=np.diff(np.r_[False,low[m],False].astype('i1'))
                choices=[(b-a,a,b)for a,b in zip(np.flatnonzero(cut==1),np.flatnonzero(cut==-1))
                          if b>=12 and a<24 and a>1 and b<34]
                if not choices:continue
                steps,x1,x2=max(choices)
                if steps<6:continue
                severity=.25*steps
                label=('sparse','intermediate','dense')[band[i[idx]]]
                ledger[label+('/possible' if physical[idx]else '/alley')]+=1
                if severity>=2.0 and physical[idx]:ledger[label+'/strong']+=1
                ia,ib=i[idx],j[idx]
                cases.append(dict(d=label,tile=file.stem,x=round(edge[idx,0],1),y=round(edge[idx,1],1),
                        angle=round(float(np.arctan2(*axis[idx,::-1])),4),span=severity,lo=(x1-17)*.25,
                        hi=(x2-18)*.25,open=round(float(along[idx]),3),w=round(float(cross[idx]),2),
                        touching=bool(physical[idx]),both=bool(given[idx]),group=int(count[ia]),
                        kinds=[int(k[ia]),int(k[ib])],flags=[int(flags[ia]),int(flags[ib])]))
    return dict(ledger),cases
def display(s):
    print('Low density, intermediate, dense. Counts refer to likely domestic plans.')
    for name in sorted(set(k.split('/')[1]for k in s)):
        print(f'{name:18}',*[s[p+'/'+name]for p in ('sparse','intermediate','dense')])
def main():
    a=argparse.ArgumentParser()
    a.add_argument('--trial',action='store_true')
    a.add_argument('--survey',action='store_true')
    a.add_argument('--name',default='rows')
    a.add_argument('--only',nargs='*')
    a.add_argument('--jobs',default=3,type=int)
    a=a.parse_args()
    home=ROOT/('stage' if a.trial else 'pack')/'Houses'
    files=[p for p in sorted(home.glob('*.roof')) if not a.only or p.stem in a.only]
    assert files
    stats=Counter();cases=[]
    with ProcessPoolExecutor(a.jobs)as pool:
        for n,(cnt,items) in enumerate(pool.map(screen,[(p,a.survey) for p in files]),1):
            stats.update(cnt);cases.extend(items)
            if n%12==0 or n==len(files):stamp('Checked',n,'of',len(files),'possible',len(cases))
    display(stats)
    write(ROOT/'logs'/(a.name+'.json'),json.dumps(dict(counts=stats,examples=cases),separators=(',',':')).encode())
if __name__=='__main__':main()
