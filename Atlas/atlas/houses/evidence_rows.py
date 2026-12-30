"""Classify ambiguous visual runs by plan family and aligned height profiles.

Keep evidence separate from drawing rules. A shared family denotes the
original envelope, not certainty of a common wall. A short gap need not
be widened if two bays are parts of the same dwelling.
"""
import numpy as np,json,sys
from collections import Counter,defaultdict
from .rowscan import ROOT,plans,ProcessPoolExecutor,cKDTree,stamp,write,LEFT,RIGHT
from .pack import DEST
from ..surface.scope import score
from ..terrain import SRC

def describe(job):
    tag,seq=job
    _,_,p,a=plans(DEST/(tag+'.roof'))
    tree=cKDTree(p)
    out=[]
    for ident,q,land in seq:
        ang=q['r'];u=np.array([np.cos(ang),np.sin(ang)]);v=np.array([-u[1],u[0]])
        c=np.array([q['x'],q['y']])
        ix=np.array(tree.query_ball_point(c,q['span']*.69+12),int)
        b=a[ix]
        at=p[ix]-c;l=b['f3']*.01;w=b['f4']*.01;d=at@u
        pick=(abs(at@v)<.375*q['width'])&(abs(d)-l*.28<q['span']*.52)&(np.abs(np.cos(b['f2']*.0001-ang))>.953)
        k=ix[pick][np.argsort(d[pick])]
        f=a[k];tp=f['f13'];flag=f['f6']
        owners=f['f12'];high=.1*(f['f7'].astype(float)+f['f8'])
        if len(k)<2:continue
        keep=(f['f7']>0)
        family_count=len(set(owners.tolist()))
        common=int(Counter(owners.tolist()).most_common(1)[0][1])
        rot=f['f2']*.0001-ang
        ends=(p[k]-c)@u
        gap=np.diff(ends)-(f['f3'].astype(float)[1:]+f['f3'][:-1])*.005
        left=(flag&np.where(np.cos(rot)>0,LEFT,RIGHT))>0
        right=(flag&np.where(np.cos(rot)>0,RIGHT,LEFT))>0
        cross=owners[:-1]!=owners[1:]
        unknown=~(right[:-1]&left[1:])
        key=str(int(tp[0]))if np.all(tp==tp[0])else 'mixed'
        roofHeight=float(np.median(high[keep]))if keep.any()else 0
        out.append(dict(id=ident,land=land,families=family_count,solitary=int(common==1),largest=common,
             total=len(f),eave=float(np.median(.1*f['f7'])),types=key,ridge=round(roofHeight,2),
             same=int(np.sum(~cross)),links=int(np.sum(~unknown)),close=int(np.sum((gap<.36)&unknown)),
             distinct=int(np.sum((gap<.36)&unknown&cross)),heighted=int(keep.sum()),
             **q))
    return out
def run(label):
    root=ROOT/'logs'
    p=json.loads((root/(label+'.json')).read_bytes())['examples']
    z=json.loads((root/(label+'_context.json')).read_bytes())['labels']
    jobs=defaultdict(list)
    for label_id,land in z.items():
        j=int(label_id);entry=p[j]
        jobs[entry['tile']].append((j,entry,land))
    data=[]
    with ProcessPoolExecutor(4)as pool:
        for i,q in enumerate(pool.map(describe,sorted(jobs.items()),chunksize=5)):
            data.extend(q)
            if i%500==0:stamp('processed',i,len(data))
    rank=score()
    traffic=np.load(SRC/'priority/interest.npz')['traffic']
    for e in data:
        j=int((e['y']+4200)/600);i=int((e['x']-64000)/600)
        e['priority']=round(float(rank[j,i]),3)
        e['track']=round(float(traffic[j,i]),3)
    write(root/(label+'_evidence.json'),json.dumps(data,separators=(',',':')).encode())
    for land in ('residential','other','farmyard','commercial'):
        for heavy in [True,False]:
            take=[e for e in data if e['land']==land and(not heavy or (e['width']>11 and e['span']>=50))]
            print(land,'deep'if heavy else 'all',len(take),'single',sum(e['families']==1 for e in take),
                'all distinct',sum(e['solitary']for e in take),'unknown touch',sum(e['close']>0 for e in take),
                'separate unknown',sum(e['distinct']>0 for e in take),'kinds',Counter(e['types']for e in take).most_common(6))
if __name__=='__main__':run(sys.argv[1])
