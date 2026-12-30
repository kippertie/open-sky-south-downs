"""Match C and unclassified DfT points to the road itself.
The width of the search is deliberately greater than half the distance
between gates. A street next to the counter is not a matching street.
"""
import numpy as np
from scipy.spatial import cKDTree
from sliproads import project
from carriageway_pairs import span,consistent

def match(s,p,routes,t,one):
    gate=np.flatnonzero((s['kind']>=5)&(s['kind']<=7)&((p['ref']==0)|(p['ref']>=40000))&
                        (p['way']>0)&((p['flags']&65)==0)&(p['tag']<16))
    station=np.flatnonzero(t[:,4]==3)
    tree=cKDTree(np.column_stack((s['x'][gate],s['y'][gate])))
    points=t[station,1:3]
    pairs=np.zeros(len(s),bool)
    choice={}
    tally=dict(paired=0,matched=0,ambiguous=0)
    key=s['index'].astype('i8')+(s['area'].astype('i8')<<32)
    for j,ids in zip(station,tree.query_ball_point(points,177.)):
        if not ids:continue
        point=t[j,1:3]
        best={}
        for k in gate[ids]:
            d,u,v,f=project(s[k],routes,point,True)
            if d<=28 and (key[k] not in best or d<best[key[k]][0]):best[key[k]]=(d,int(k),u,v,f)
        group=sorted(best.values(),key=lambda x:x[:2])
        if not group:continue
        d,i,u,v,f=group[0]
        if d>11.:continue
        if any(z[0]<d+2.5 and abs(z[4]@f)<.88 for z in group[1:]):
            tally['ambiguous']+=1
            continue
        valid=[group[0]]
        if one[i]:
            for q in group[1:]:
                h,k,a,w,g=q
                if not one[k] or s['kind'][k]!=s['kind'][i] or f@g>-.959 or p['way'][k]==p['way'][i]:continue
                # Look for a narrow reservation on the right and almost
                # constant width before and beyond the counter in both directions.
                if np.hypot(*(v-w))>22:continue
                if consistent(v+point,f,span(routes[s[k]['area']],s[k]['index'],a)) is None:continue
                if consistent(w+point,g,span(routes[s[i]['area']],s[i]['index'],u)) is None:continue
                valid.append(q);tally['paired']+=1
                break
        tally['matched']+=1
        for d,i,u,v,f in valid:
            other=i+(-1 if s['s'][i]>u else 1)
            for k in [i,other]:
                if k<0 or k>=len(s) or key[i]!=key[k] or p['ref'][i]!=p['ref'][k]:continue
                if p['flags'][k]&65 or p['tag'][k]>8:continue
                reach=abs(s['s'][k]-u)
                if reach>321.:continue
                if k not in choice or choice[k][0]>reach:
                    choice[k]=(reach,int(j))
                    pairs[k]=len(valid)==2
    idx=np.fromiter(choice,'i8')
    dt=np.fromiter([x[1] for x in choice.values()],'i8')
    print('Minor count supports',tally,'gates',len(idx),flush=True)
    return idx,dt,pairs,tally
