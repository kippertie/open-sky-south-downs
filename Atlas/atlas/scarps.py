"""Periodic rock fracture, lichen and rough grass. No photographic inputs.

Channel RG stores local normals, B holds weathering and dark joints,
A is a pasture / moss growth field, independent of bedding direction.
The shader projects this onto the actual hill and moves illumination
with the simulated sun. It never changes survey or collision heights.
"""
from .terrain import SRC,write
import cv2, numpy as np,struct,zlib
N=2048
def build(seed=7815362):
    r=np.random.default_rng(seed)
    y,x=np.indices((N,N),dtype=np.float32)
    def field(nx,ny=None,px=x,py=y):
        nz=ny or nx
        cell=r.uniform(-1.,1.,size=(nz,nx)).astype('f4')
        return cv2.remap(cell,px*(nx/N),py*(nz/N),cv2.INTER_CUBIC,borderMode=cv2.BORDER_WRAP)
    def blur(v,k):
        b=cv2.copyMakeBorder(v,k,k,k,k,cv2.BORDER_WRAP)
        return cv2.GaussianBlur(b,(2*k+1,2*k+1),0)[k:-k,k:-k]
    def unit(v):
        return (v-v.mean())/v.std()
    def wash():
        return (51*field(7)+22*field(16)+10*field(38)+4.8*field(91)+
                2.4*field(223)+1.17*field(463)+.66*field(972))
    # Curving joints rather than an axis-aligned grid. Each group is
    # periodic on both axes. Lateral gullies both incise and disrupt beds.
    a=x+wash()
    b=y+wash()*.55
    spine=field(17,7,a,b)
    step=field(9,26,a,b)
    cleavage=field(36,23,a,b)
    chip=field(75,54,a,b)
    fine=field(194,146,a,b)
    plates=field(5,8)
    coarse=field(121,318,a,b)
    grit=field(567)+.65*field(1354)
    def cut(t):
        # A narrow open crack and a raised lip on one side.
        return np.tanh(t*3.8)*.26-np.exp(-np.abs(t)*6.)-.37*np.exp(-np.abs(t)*26.)
    rock=(10.*plates+5.3*step+4.7*spine+5.1*cut(step)+3.5*cut(spine)+
          2.69*cut(cleavage)+2.11*cleavage+1.15*chip+1.4*cut(chip)+
          .65*fine+.57*cut(fine)+.31*grit+.22*coarse)
    # Share normals across the shoulders of large outcrops so their
    # highlights survive a smaller projected footprint high above them.
    d1=blur(rock,2);d2=blur(rock,9);d3=blur(rock,28)
    h=.57*rock+1.21*d1+1.37*d2+1.35*d3
    def slope(axis):
        return (np.roll(h,1,axis)-np.roll(h,-1,axis))*.5
    u=slope(1);v=slope(0)
    w=(1.36+u*u+v*v)**-.5
    umbra=unit(.56*(rock-d1)+.52*(rock-d2)+.26*(rock-d3))
    sunward=unit(.62*umbra+.19*grit+.16*coarse+.18*step+.23*field(45)+.23*field(8))
    # Separate isotropic shapes for smaller heather clumps, moss, and
    # the more occasional long fingers of turf running down a gully.
    clump=field(29,23,a,b)
    growth=unit(.32*field(8,12)+.46*clump+.35*field(63,87,a,b)+
                .33*field(137,143,a,b)+.30*field(328)+.26*field(770)+.24*grit+.14*umbra)
    pixels=np.stack([.5+.5*u*w,.5+.5*v*w,.501+.198*sunward,.5+.188*growth],-1)
    return np.rint(pixels.clip(0,1)*255).astype('u1')
def validate(a):
    assert a.shape==(N,N,4) and a.dtype==np.uint8
    for axis in (0,1):
        jump=np.abs(a.astype('f4')-np.roll(a,1,axis=axis))
        ratio=jump.take(0,axis=axis).mean((0,))/jump.mean((0,1))
        print('join / typical difference',axis,ratio)
        assert np.max(ratio)<1.42 and np.min(ratio)>.60
    assert np.all(np.abs(a.mean((0,1))-127.5)<4.)
    return a
def main():
    a=validate(build())
    data=a.tobytes()
    dst=SRC.parent/'pack/Surface/Crags.bin'
    write(dst,struct.pack('<8sII',b'OSCRAG01',N,zlib.crc32(data))+data)
    print(dst.name,len(data),'bytes')
if __name__=='__main__':main()

