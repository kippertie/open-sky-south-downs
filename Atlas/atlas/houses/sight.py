"""Choose actual matched surfaces to compare at a similar angular size."""
from .decorate import ROOT,plans,fmt
from pathlib import Path
from math import atan2,degrees,cos,sin
import numpy as np
from scipy.spatial import cKDTree
def read(key,trial=True):
    base=ROOT/('stage' if trial else 'pack')/'Houses'
    p=base/(key+('.bin'if key=='Downs'else '.roof'))
    raw=p.read_bytes()
    (x,y,*_),sizes,a=plans(raw,key=='Downs')
    k,q=fmt.read(p.with_suffix('.tint'),sizes,x,y,raw)
    return a[k],q

def view(name,h,d,sign,dist=45,slope=.42,time=13.4):
    x,y,r,l,w=h[:5]
    face=d['b'] if d['flags']&4 else 0
    if not sign:sign=(1 if face>0 else -1)if face else (-1 if cos(r)>0 else 1)
    dx=sign*dist*(-sin(r)-.425*cos(r))
    dy=sign*dist*(cos(r)-.425*sin(r))
    return ' '.join(map(str,(name,round(x+dx),round(y+dy),round(5.7+dist*slope),round(degrees(atan2(-dx,-dy)))%360,
             -round(degrees(atan2(slope,1.085))),59,1568,189,time)))
def run():
    result=[]
    for key,name in [('460000_127800','Alton'),('520000_103800','Brighton'),
                        ('268000_367800','Clwyd'),('352000_163800','Bristol')]:
        a,q=read(key)
        k=q['flags']&1!=0;a=a[k];q=q[k]
        if not len(a):continue
        ids=cKDTree(a[:,:2]).query_ball_point(a[:,:2],29)
        score=[len({tuple(i)for i in q['wall'][j]})*3+len(j)for j in ids]
        i=np.argmax(np.array(score)+((a[:,6].astype('u1')&2)>0)*1.75)
        for j,sign in enumerate([1,-1]):
            result.append(view(name+str(j),a[i],q[i],sign,39,.434,13.2))
    for key,name in [('388000_67800','Purbeck'),('316000_667800','Edinburgh'),
                      ('436000_103800','NewForest'),('Downs','Downs'),('448000_79800','Solent')]:
        a,q=read(key)
        k=(q['flags']&(4 if key=='Downs'else 8))!=0;a=a[k];q=q[k]
        if not len(a):continue
        count=cKDTree(a[:,:2]).query_ball_point(a[:,:2],25,return_length=True)
        i=np.argmax(count+q['length']*.026)
        result.append(view(name,a[i],q[i],0,31,.74,12.))
        if name in ('Edinburgh','Downs'):result.append(view(name+'High',a[i],q[i],0,85,.82,12.))
    Path('atlas/sight.txt').write_text('\n'.join(result)+'\n')
if __name__=='__main__':run()

