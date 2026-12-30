"""Check tie-in of sampled tracks and the shared 144 m panel apron.
Uses the encoded 2 m ground layer and an independently projected ridge
or cross-country camera footprint. No track or pilot data are read.
"""
import numpy as np,cv2
from types import SimpleNamespace
from .registration import Register
from ..terrain import SRC,name
from .format import PACK,HEADER,decode

def check_gutter(a,b,horizontal):
    q,r=a.grid,b.grid
    if horizontal:q,r=q.T,r.T
    assert np.array_equal(q[-72:],r[:72])
    for m in (1,2,3):
        p=SimpleNamespace(s=a.y+9000,w=a.x+9000,n=3144//m,step=m)
        q=a.piece(p)
        if horizontal:p.w+=3000
        else:p.s+=3000
        r=b.piece(p)
        if horizontal:q,r=q.T,r.T
        assert np.array_equal(q[-144//m:],r[:144//m])
    return np.count_nonzero(r[:48]&255)

def image(x,y,k):
    file=PACK/'Surface'/(name(x,y)+'.pan')
    with file.open('rb')as f:
        _,e,n,*lengths=HEADER.unpack(f.read(HEADER.size))
        assert e==x and n==y
        f.seek(sum(lengths[:4+k]),1)
        return decode(memoryview(f.read(lengths[4+k])),3072)

def detect(x,y,col,row,run=None):
    x0=x+3000*col;y0=y+3000*row
    ref=Register(x,y)
    img=ref.piece(SimpleNamespace(s=y0-72,w=x0-72,n=3144,step=1))
    src=SRC/'study'/run if run else None
    if src:
        shade=cv2.imread(str(src/(name(x0,y0)+'.jpg')),cv2.IMREAD_GRAYSCALE)[::-1]
        opacity=cv2.imread(str(src/(name(x0,y0)+'.png')),cv2.IMREAD_GRAYSCALE)[::-1]
    else:
        colour,aux=image(x,y,col+4*row)
        shade=cv2.cvtColor(colour,cv2.COLOR_RGB2GRAY)
        opacity=aux
        img=img[36:-36,36:-36];x0+=36;y0+=36
    assert shade.shape==img.shape==opacity.shape
    crop=(img&255)>>5
    core=((crop==3)|(crop==4))&(opacity<2)
    interior=cv2.erode(core.astype('u1'),np.ones((23,23),'u1'))
    # Chop off known field boundaries and measured trees before using
    # within-field luminance differences to locate the compressed soil.
    y0-=108000+72;x0-=502000+72
    v,u=np.nonzero(interior)
    v,u=v[::3],u[::3]
    code=img[v,u].astype('i4')
    x=x0+u+.5;y=y0+v+.5
    theta=np.pi*(code&31)/32.
    spacing=np.where(code>255,24,18+6*(((code&255)*5+2)%3))
    phase=y*np.cos(theta)-x*np.sin(theta)+1.12*np.sin(.006*x+.004*y)
    dist=np.abs(phase-np.rint(phase/spacing)*spacing)
    lum=shade.astype('f4')
    residual=(lum-cv2.GaussianBlur(lum,(17,17),2.7))[v,u]
    contrast=float(residual[(dist>=3.7)&(dist<=5.5)].mean()-residual[dist<=1.42].mean())
    trace=[round(float(residual[(dist>=i*.4)&(dist<(i+1)*.4)].mean()),2)for i in range(9)]
    print(run or 'release',len(u),'contrast',round(contrast,3),'profile',trace)
    return contrast

def main():
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('--release',action='store_true',help='Use encoded panels in the production build')
    args=p.parse_args()
    main=Register(460000,139800)
    for offset in ((12000,0),(0,12000)):
        nxt=Register(460000+offset[0],139800+offset[1])
        print('shared cells',offset,check_gutter(main,nxt,offset[0]!=0))
    del main,nxt
    sites=[(436000,79800,3,2),(460000,139800,1,0),(460000,139800,2,0)]
    if args.release:
        # Subtract local mean brightness. In a worn tramline pair the
        # middle two metres should be darker than the crop on either side.
        for x,y,i,j in sites+[(460000,139800,3,2),(460000,139800,0,2)]:
            d=detect(x,y,i,j)
            if not np.isfinite(d) or d<=1.:
                raise ValueError(('No track contrast at mapped position',x,y,i,j,d))
        return
    for x,y,i,j in sites:
        a=detect(x,y,i,j,'panTrialA')
        b=detect(x,y,i,j,'colour')
        assert b>1. and b-a>1.
if __name__=='__main__':main()
