"""Synthetic continuous, stepped and open lanes at different bearings."""
from collections import Counter
from .notches import cuts
from .masses import *
from .relief import Surface
from .pack import profiles
from .estates import broad,compare
from shapely.affinity import rotate,translate

def scenario(angle,width,low,depth,code=1,hole=False,shared=False):
    side=120;cx=cy=60.
    c,s=cos(angle),sin(angle)
    g=sh.box(-16,-5,16,5)
    if depth<9.99:g=g.difference(sh.box(-width/2,-6,width/2,-depth/2)).difference(sh.box(-width/2,depth/2,width/2,6))
    rows,cols=np.indices((side,side))
    u=(cols+.5-cx)*c+(rows+.5-cy)*s;v=(rows+.5-cy)*c-(cols+.5-cx)*s
    high=np.maximum(1,42-np.rint(np.abs(v)*1.83)).astype('u1')
    z=np.where((abs(v)<=5.05)&(abs(u)<=16.1),high,1)
    z[(abs(u)<width/2)&(abs(v)<(depth/2+.03))]=low
    if hole:z[(abs(u)<width*.51)&(abs(v)<(depth/2+.08))]=0
    surf=Surface.__new__(Surface);surf.side=side;surf.x=surf.y=0;surf.grid=z
    surf.sparse=np.zeros((24,24),'u1')
    g=translate(rotate(g,angle,origin=(0,0),use_radians=True),cx,cy)
    xy=[(cx+i*c,cy+i*s)for i in [-12.,-5.,5.,12.]]
    stats=Counter();linked=[(9.,(c,s),(60+16*c,60+16*s),1)] if shared else []
    out=list(fit(g,(cx,cy),(32.,10.,angle),g.area,(code,0,0,0,0,0,0),xy,linked,False,surf,stats))
    profiles(out,surf,stats)
    return out,stats

def roof_direction(angle,path):
    from .ridgelines import transverse
    rows,cols=np.indices((80,80));c,s=cos(angle),sin(angle)
    u=(cols-39.5)*c+(rows-39.5)*s
    v=(rows-39.5)*c-(cols-39.5)*s
    distance=abs(u if path else v)
    q=np.rint(1+5*np.clip(8.-.72*distance,0.,9.)).astype('u1')
    surf=Surface.__new__(Surface);surf.side=80;surf.x=surf.y=0;surf.grid=q
    b=Bay(40.,40.,angle,7.8,10.7,0,FITTED|ATTACHED|RIGHT|MEASURED,12,(1,0,0,0,0,0,0),52,28)
    pos=b.corners();flags=b.flags
    stats=Counter();transverse([b],surf,stats)
    assert b.corners()==pos and b.flags==flags
    assert (b.meta[4]==6)==path,(angle,path,b.meta)
    if path:assert abs(b.h-52)<=5 and abs(b.rise-28)<=6
def test():
    for angle in (0,.3,.501,.77,1.52,1.67,2.91):
        for path in (True,False):roof_direction(angle,path)
        for depth in (6,10):
            result,stats=scenario(angle,5,17,depth)
            assert stats['stepped_groups']==stats['low_joins']==1,(angle,depth,stats)
            assert sum(p.use==0 for p in result)==4
            left,right=[q for q in result if q.use==0][1:3]
            assert not left.flags&RIGHT and not right.flags&LEFT
            low,=[q for q in result if q.meta[0]==12]
            assert low.h+low.rise in range(30,36)
        for args in [(5,37,10),(1.,17,10),(5,17,10,1,True),(5,17,10,7),(5,17,10,6),(5,17,10,1,False,True)]:
            result,stats=scenario(angle,*args)
            assert not stats['stepped_groups'],(angle,args)
        out,stats=scenario(angle,4.5,1,10)
        assert not stats['low_joins']
    # Strong polygon match, weak business, school grounds, adjacent shed.
    site=sh.box(0,0,55,14)
    data=[dict(evidence=ev,category=tag,geometry=g) for ev,tag,g in [
            ('building_type','warehouse',site),
            ('os_functional_site','school',sh.box(180,-150,605,280)),
            ('business_point','office',sh.box(95,-15,161,25))]]
    a,b,c=compare(np.array([translate(site,x)for x in (0,60,100,200)]),data)
    assert a.tolist()==[15,0,0,0] and b.tolist()==[False,False,False,True]
    assert c.tolist()==[True,True,False,False]
    assert broad(255,11,78,17,1190,5,5.2,5.4,0,True,True)==0
    assert broad(0,9,67,16,958,5.6,5.8,6,0,False,True)==15
    assert broad(11,3,33,11,366,5.6,6.,6.4,0,False,False)==11
    assert broad(0,6,58,31,1317,4.8,5.4,5.6,2,False,False)==16
    assert broad(11,4,32,8.5,263,5.6,6.5,7.6,0,False,False)==0
    print('63 rotated profiles, 14 ridge orientations and mixed institutional, farm and housing contexts passed.')
if __name__=='__main__':test()
