"""Mixed farmyards, passageways and genuine attached housing."""
from .purpose import context,choose,classify,upper_floors,structural_plate
from .masses import *
from .passages import open_detached
from .compounds import cluster
from .portal import T,model
from types import SimpleNamespace
from collections import Counter
from unittest.mock import patch

def multiple():
    land=SimpleNamespace(metre=lambda x,y:False,grid=None)
    pts=[(-12,0),(-4,0),(4,0),(12,0)]
    def fit(g):
        return [b for b in cluster(g,0,0,32,9.,0,pts,(1,)*7,FITTED,99,land,Counter())if b.use==0]
    outline=sh.box(-16,-4.5,16,4.5)
    cases=fit(outline)
    assert [t.flags&(LEFT|RIGHT) for t in cases]==[RIGHT,LEFT|RIGHT,LEFT|RIGHT,LEFT]
    result=fit(outline.difference(sh.box(-1.45,-4.5,1.45,4.39)))
    assert len(result)==4 and [t.flags&(LEFT|RIGHT) for t in result]==[RIGHT,LEFT,RIGHT,LEFT]
    assert (result[2].x-.5*result[2].l)-(result[1].x+.5*result[1].l)>1.05

def split(angle,reverse=False,attached=False,second=5,orthogonal=False):
    off=8.16
    a=np.array([cos(angle),sin(angle)])
    hi=a*off
    t=Bay(0.,0.,angle,8.,10.,0,FITTED,0,(5,)*7)
    u=Bay(*hi,angle+(pi if reverse else pi*.5 if orthogonal else 0.),
          10. if orthogonal else 8.,8. if orthogonal else 10.,0,FITTED,0,(second,)*7)
    if attached:u.flags|=ATTACHED|LEFT
    old=[t.corners(),u.corners()]
    stats=Counter();open_detached([t,u],stats)
    if attached:
        assert old==[t.corners(),u.corners()]
    else:
        p=np.array(t.corners())@a;q=np.array(u.corners())@a
        assert np.isclose(p.min(),-4.)and np.isclose(q.max(),off+4.)
        assert q.min()-p.max()>.88 and stats['detached_eaves']==2

def test():
    db={'farmyard':np.array([sh.box(-100,-100,100,100)]),
        'residential':np.array([sh.box(45,-90,100,100)])}
    p=np.array([[0,0],[50,0],[114,0],[132,0]])
    assert context(db,p,np.array([62.,54.,55.,55.]),np.zeros(4)).tolist()==[11,255,255,0]
    # A perfect barn shape cannot erase a cottage, farmhouse, terrace or
    # independently surveyed house linked to a neighbour.
    meta=np.zeros((10,7),'u1');meta[:,0]=[0,1,1,2,3,4,5,6,7,9]
    fake=SimpleNamespace(grid=None,sparse=np.zeros((200,200),'u1'),x=-500,y=-500,side=1000)
    with patch('atlas.houses.purpose.landuse.read',return_value=db):
        s=np.ones(10)
        assert classify(0,0,meta,np.zeros((10,2)),s*62,s*15,s*0,s*925,{0:[0]*6},{2:[]},fake,Counter())=={0:11,1:11}
    assert choose(11,4,32,8.5,263,5.6,6.5,7.6,0)==0
    assert choose(11,1,16,12,155,3.6,4.5,5.6,1)==0
    assert choose(15,8,61,14,860,3.8,4.5,5.1,1)==15
    assert choose(255,8,61,14,860,3.8,4.5,5.1,1)==0
    assert choose(16,5,34,8,263,5.6,6.5,7.6,2)==0
    assert choose(0,8,61,12,688,0.,0.,0.,0)==0
    assert choose(0,12,73,16,1130,11.,12.,13.,4)==8
    land=SimpleNamespace(above=lambda x,y:(np.where(x>-.45,63,5),True))
    assert upper_floors(land,[(i,3.)for i in range(-2,16)],0)
    assert not upper_floors(land,[(i,3.)for i in range(-12,10)],0)
    n,q,rise,plate=model((np.round((5.2+T*2.6)*5)+1).T)
    assert np.array_equal(n,[1,2,3]) and np.all(q>.98)
    assert np.allclose(rise,2.6,atol=.1)and np.allclose(plate,5.2,atol=.1)
    def plate(k=1,code=15,height=(6.8,7.,7.2),levels=0,form=0,n=4,linked=True):
        return structural_plate(code,k,572.,34.,16.76,n,levels,form,*height,0,linked)
    assert plate()==15
    assert plate(height=(3.9,5.5,7.85))==0
    assert all(plate(k=k)==0 for k in (2,3,4,5,6,7,9,10))
    assert all(plate(code=c)==0 for c in (255,0,11,16))
    assert plate(form=2)==plate(levels=3)==plate(linked=False)==0
    assert plate(code=16,height=(24.2,24.6,24.8),n=46)==16
    assert plate(code=255,height=(19.,20.,23.),k=2,n=28)==8
    assert plate(code=255,height=(0.,.2,24.),n=11)==0
    assert plate(code=255,height=(18.2,18.3,18.9),k=7,n=16)==0
    multiple()
    for a in (0,.453,1.28,2.97):
        for s in (5,1):
            split(a,second=s);split(a,reverse=True,second=s)
            split(a,attached=True,second=s);split(a,orthogonal=True,second=s)
    print('Passed mixed use, shared walls, alley, detached clearances and 1–3 surveyed pitches.')
if __name__=='__main__':test()
