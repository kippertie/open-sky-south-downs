"""World-anchored 2m soil and tramline modulation, adapted from LashamFinish.py."""
import cv2,numpy as np
def ramp(a,lo,hi):
    t=np.clip((a-lo)/(hi-lo),0,1)
    return t*t*(3-2*t)
def blur(a,v):return cv2.GaussianBlur(a,(0,0),v)
def luma(a):return a[:,:,0]*.29+a[:,:,1]*.58+a[:,:,2]*.13
def noise(x,y,w,h,step):
    a,b=x//step-2,y//step-2
    i=np.arange(a,a+w//step+7,dtype='i8')[None,:];j=np.arange(b,b+h//step+7,dtype='i8')[:,None]
    t=(i*920419813+j*1946815997+step*32239).astype('u4')
    t^=t>>16;t*=np.uint32(0x7feb352d);t^=t>>15;t*=np.uint32(0x846ca68b);t^=t>>16
    g=t.astype('f4')*(3.4641/4294967296.)-1.73205
    ux=(np.arange(w,dtype='f4')+x-a*step)/step
    uy=(np.arange(h,dtype='f4')+y-b*step)/step
    return cv2.remap(g,np.broadcast_to(ux,(h,w)),np.broadcast_to(uy[:,None],(h,w)),cv2.INTER_CUBIC)
def make(ax,ay,tag,dist,canopy,summer,spring):
    h,w=tag.shape
    if not tag.any():return np.full_like(tag,128)
    x=(ax-502000)+np.arange(w,dtype='f4')[None,:]*2+1
    y=(ay-108000)+np.arange(h,dtype='f4')[:,None]*2+1
    slow,loam,wet,fibres,crumb=[noise(ax//2,ay//2,w,h,k) for k in (78,24,11,4,2)]
    A=luma(summer.astype('f4'));B=luma(spring.astype('f4'))
    season=np.clip(.52*(A-blur(A,2.11))+.74*(B-blur(B,1.65)),-19,19)
    anomaly=cv2.resize(season,(w,h),interpolation=cv2.INTER_CUBIC)
    tops=cv2.resize(canopy,(w,h),interpolation=cv2.INTER_CUBIC)
    sl=np.s_[:,:]
    q=np.sin(tag.astype('f4')*59.187)
    shade=blur(np.minimum(1.,tops*.038),2.4)
    why=tag[sl]
    kind=why>>5
    d=dist[sl].astype('f4')-1.
    theta=(why&31).astype('f4')*(np.pi/32.)
    sin,cos=np.sin(theta),np.cos(theta)
    u=x*cos+y*sin
    v=y*cos-x*sin
    grain=(kind==3)|(kind==4)
    # Same wheel centres used in pastureLight for the sub-metre pair.
    spacing=18.+6.*((why.astype('i4')*5+2)%3).astype('f4')
    bend=v+1.12*np.sin(.006*x+.004*y)
    run=bend/spacing
    inside=ramp(d,6.5+2.5*q,15.+2.*q)
    tyre=(run-np.rint(run))*spacing
    passMark=np.exp(-.5*(tyre/1.22)**2)
    bands=np.sin(run*2*np.pi+.18*loam)+.63*np.sin(run*3.14159265+.17*wet)
    # Drainage, lodging, missed patches and wheel damage are strongest
    # where the two real observations show high local contrast.
    soil=.33*slow+loam*.49+wet*.31+fibres*.23+crumb*.15
    stress=ramp(soil+.016*anomaly,.47,1.26)
    pattern=np.cos(.092*u+.28*wet+.36*slow)
    passes=2.58*bands+1.81*pattern+1.21*np.cos(.73*v+.47*wet)
    raised=passes-(8.1+3.*q+1.5*wet)*passMark
    rim=blur(d,1.36)
    head=-11.*np.exp(-.5*((rim-6.5-1.55*q)/1.18)**2)
    head+=3.3*np.cos(.94*rim+.29*wet)
    verge=ramp(d,.5,6.)
    area=(.52*anomaly+soil*5.4+stress*6.8+crumb*2.54+fibres*1.6)
    result=np.where(grain,area+(inside*raised+(1.-inside)*head)*( .83+.16*loam),
        area*.91+1.35*np.sin(v*.79+.42*wet)+2.2*soil)
    result*=.85+.15*verge
    result-=10.*(1.-verge)*(.95+.15*loam)
    result-=27.*shade
    result=np.where(kind==0,0.,result)
    return np.uint8(np.clip(np.rint(result*.45)*4.+128.,56.,200.))
