"""Synthetic boundaries including a shared roof and a missing return."""
from .passages import open_ends
from .masses import *
from collections import Counter
from types import SimpleNamespace

def check(width,linked=False,void=False,angle=0.,short=False,reverse=False):
    h=np.zeros((100,100),'u1')
    x,y=np.meshgrid(np.arange(100)+.5,np.arange(100)+.5)
    u=(x-50)*cos(angle)+(y-50)*sin(angle)
    v=-(x-50)*sin(angle)+(y-50)*cos(angle)
    h[:]=1
    h[(abs(u)<=8.)&(abs(v)<4.1)]=34
    h[(abs(u)<.5*width)&(abs(v)<(1.37 if short else 4.24))]=0 if void else 2
    survey=SimpleNamespace(x=0,y=0,side=100,grid=h)
    ps=[]
    for sign in (-1,1):
        inv=reverse and sign>0
        edge=RIGHT if sign==-1 or inv else LEFT
        flags=FITTED|ATTACHED|edge|(LINKED if linked else 0)
        ps.append(Bay(50+4*sign*cos(angle),50+4*sign*sin(angle),angle+(pi if inv else 0.),8.,8.,0,flags,54,(3,)*7))
    before=[q.corners()for q in ps]
    count=Counter()
    open_ends(ps,survey,count)
    clipped=width and not void and not short and (not linked or width>=2.5)
    if clipped:
        assert not any(p.flags&(LEFT|RIGHT|ATTACHED|LINKED)for p in ps),ps
        for p,old in zip(ps,before):
            assert 5.25<=p.l<7.64 and p.w==8.
            assert np.isclose(np.min(np.linalg.norm(np.array(p.corners())-np.array(old),axis=1)),0.)
        assert count['joint_confirmed']==1
    else:assert [q.corners()for q in ps]==before
    return ps

if __name__=='__main__':
    check(0.)
    check(2.)
    check(2.,True)
    check(3.1,True)
    check(3.1,False,True)
    check(3.1,False,False,.49,True)
    for angle in (.15,.33,.69,1.29,1.57,1.92,2.92):
        # At cardinal angles a 2.9 m gap can sample as just two cells.
        check(3.23,True,False,angle,False,True)
        check(2.38,False,False,angle)
    print('All 20 seam checks passed')

