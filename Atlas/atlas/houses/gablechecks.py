"""Matched cameras for measured front-gable rows and changes of use."""
from .rowscan import *
from math import sin,cos,atan2,degrees
from ..monuments.sample import evaluate

def groups_for(f):
    x,y,p,q=plans(f)
    candidates=np.flatnonzero((q['f11']&7)==6)
    if not len(candidates):return []
    points=p[candidates]
    labelled=q[candidates]
    r=.0001*labelled['f2']
    count=cKDTree(p).query_ball_point(points,110,return_length=True)
    pairs=cKDTree(points).query_ball_point(points,20)
    hits=[]
    for i,ids in enumerate(pairs):
        xyz=points[ids]-points[i]
        c,s=cos(r[i]),sin(r[i])
        aligned=(np.abs(np.sin(r[ids]-r[i]))<.22)&(abs(xyz[:,1]*c-xyz[:,0]*s)<2.36)
        k=int(aligned.sum())
        if k<2:continue
        # Prefer several cross ridges in less dense settings, then distance to Lasham.
        a,b=points[ids][aligned].mean(0)
        score=3.9*min(4,k)-count[i]*.045+min(1.5,q['f8'][candidates[i]]*.05)-.000022*np.hypot(a-467500,b-142438)
        hits.append((score,(a,b,r[i],k,f.stem)))
    return hits
def main():
    places=[]
    for file in sorted((ROOT/'cache/study/before').glob('*.roof')):
        v=groups_for(ROOT/'pack/Houses'/file.name)
        if v:places.append(max(v))
    cameras=[]
    for n,(score,(x,y,r,k,f))in enumerate(sorted(places,reverse=True)[:6]):
        for i in range(2):
            a=r+(.52 if not i else 2.73)
            d=(37.5 if not i else 29.);h=14.19 if not i else 9.64
            p=(x+sin(a)*d,y-cos(a)*d)
            cameras.append((f'Facing{n}'+('b'if i else ''),p,(x,y),a,d,h,n))
    grades=evaluate([p for _,q,z,*_ in cameras for p in (q,z)]).reshape(-1,2)
    for (title,(x,y),_,a,d,h,i),(src,dst)in zip(cameras,grades):
        pitch=degrees(atan2(dst['z']+4.56-max(0.,src['z'])-h,d))
        print(f'{title} {x:.2f} {y:.2f} {h:.2f} {(-degrees(a))%360:.3f} {max(-54.,min(5.,pitch)):.2f} 71 1680 {183+i} {15.47 if i%2 else 10.39}')
if __name__=='__main__':main()
