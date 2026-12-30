"""Small deterministic tests for the aerial imprint of placed models."""
from .plots import Stamp
from .profiles import Skyline
from ..monuments.model import *
from tempfile import TemporaryDirectory

def draw(patches,x,y,base,step=1):
    p=Stamp(None,x,y,step)
    p.earth=p.blank('f4');p.earth.fill(base)
    colour=np.zeros((p.n,p.n,3),'u1');kind=p.blank()
    patches.project(p,colour,kind)
    return colour,kind

def main():
    # Straddle a 600 m page corner and a 3 km panel seam. Write a higher
    # roof first and a brighter lower one afterwards. A steep fascia
    # must not become a painted stripe.
    e,n=472000,151800
    atlas=Model()
    def box(radius,z0,tile=SLATE,rgb=(113,116,138)):
        q=[(e+radius*u,n+radius*v,z0)for u,v in ((-1,-1),(1,-1),(1,1),(-1,1))]
        atlas.face(q,rgb,tile,LOCAL)
    box(7,66);box(14,62,CLAY,(186,87,68))
    box(10,101,ROCK,(50,90,32))
    atlas.wall((e-18,n),(e+19,n),59.,150.,(183,44,112),ZINC,LOCAL)
    atlas.mask(e,n,0,11.,8.,54.,69.,ROOF)
    atlas.mask(e+20,n,0,8.,12.,54.,70.,TREE|SOLID)
    with TemporaryDirectory(dir=ROOT/'tmp')as work:
        folder=Path(work)
        atlas.save(folder/'Monuments')
        profiles=Skyline(folder,e,n)
        test=profiles.keep(np.array([[5.,-1.],[-6.4,3.],[2.,-4.47],[20.,0.],[0.,0.],[45.,20.]]))
        assert test.tolist()==[False,True,False,True,False,True]
        for step in (1,2,3):
            a,k=draw(profiles,e-3072,n-3072,57.,step)
            b,g=draw(profiles,e-72,n-72,57.,step)
            band=144//step
            assert np.array_equal(a[-band:,-band:],b[:band,:band])
            assert np.array_equal(k[-band:,-band:],g[:band,:band])
            offset=72//step
            assert g[offset,offset]==16+(66-57)*5
            assert b[offset,offset,2]>128
            assert g[offset,offset+10//step]==16+(62-57)*5
            assert b[offset,offset+10//step,0]>169
            assert g[offset,offset+24//step]==0
            if step==1:assert (g>0).sum()==28*28
            del a,b,g,k
        a,k=draw(profiles,e-72,n-72,68.,2)
        assert not k.any()
        print('Projected neighbouring faces, occlusion, masks, paint and all samples in three overlap strips agree.')
if __name__=='__main__':main()
