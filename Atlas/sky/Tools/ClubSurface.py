"""Paint recreational airfield base materials from the metric survey.
Geometry and masks are original, not sampled from an aerial photograph.
Call with the AtlasRoutes data directory and the output Data directory.
"""
from pathlib import Path
import json, math, cv2, sys
import numpy as np
from PIL import Image
root,dst=map(Path,sys.argv[1:3])
rng=np.random.default_rng(793571)
dims=[(-35352,36144,2304,1424,0,0,"hampshire",60261654),
      (4780,7364,1116,928,0,1440,"west-sussex",275974695),
      (45536,6663,1120,928,1184,1440,"east-sussex",426557533)]
atlas=np.zeros((4096,2304,4),np.uint8)
for i,(x,y,w,h,ox,oy,t,way) in enumerate(dims):
    # Column vectors in metres. All rosettes and grass ruts run along
    # the real flying direction. Fine paint is resolved in the shader.
    X=x+.5+np.arange(w,dtype='f4')[None,:]
    Y=y-.5-np.arange(h,dtype='f4')[:,None]
    lines=json.loads((root/(t+'.air.json')).read_text())
    blank=lambda:np.zeros((h,w),'u1')
    def line(pts):
        return np.int32(np.rint(4*(np.array(pts)-[x,y])*[1,-1]-2))
    def fill(im,pts,v):
        cv2.fillPoly(im,[line(pts)],v,lineType=cv2.LINE_AA,shift=2)
    def stroke(im,pts,v,r):
        cv2.polylines(im,[line(pts)],False,v,r,cv2.LINE_AA,shift=2)
    def noise(n,a):
        return a*cv2.resize(rng.standard_normal((max(2,h//n),max(2,w//n)),dtype='f4'),(w,h),interpolation=cv2.INTER_CUBIC)
    def strip(x0,y0,x1,y1):
        d=math.hypot(x1-x0,y1-y0)
        c=(x1-x0)/d;s=(y1-y0)/d
        return (X-x0)*c+(Y-y0)*s,(Y-y0)*c-(X-x0)*s,d
    def soft(z):return np.clip(z,0,1)
    def rect(u,v,d,a,r):
        return soft(.5+np.minimum(np.minimum(u,d-u),a-np.abs(v))/r)
    strip0=[(-35073.9,35501.5,-33370.6,35660.5),(5166.3,6762.85,5532.15,7207.85),(45736,5859,46442,6238)][i]
    u,v,d=strip(*strip0)
    field=blank()
    for mid,tag,ref,name,surface,width,pts in lines:
        if mid==way:fill(field,pts,255)
    # Stay away from bordering woods and roads. Harden the fitted grass
    # under the strips while retaining the underlying hue in the margins.
    depth=cv2.distanceTransform(field,cv2.DIST_L2,5)
    irregular=noise(58,2.8)+noise(17,2.4)+noise(3,1.8)
    turf=rect(u,v,d,[139,64,79][i],11.)
    alpha=(.31+.43*turf)*soft((depth+irregular-4.)/17.)
    if i==0:
        alpha*=1.-.85*soft((Y-35765)/50)
        alpha*=1.-.74*soft((-X-34735)/82.)*soft((35380-Y)/45.)
    if i==1:
        # The historic field raster shows tramlines through the clubhouse
        # apron and glider grid. Resolve those as mown turf right to the
        # farm boundary, including the northern trailer rail.
        clean=blank()
        fill(clean,[(4954,6891),(5025,6794),(5327,6691),(5412,6707),(5460,6856),
                    (5588,7163),(5498,7262),(5214,6998),(5063,6931)],255)
        inside=cv2.distanceTransform(clean,cv2.DIST_L2,5)
        alpha=np.maximum(alpha*soft((Y-6693.)/37.),(.925+.052*turf)*soft((inside+irregular*.42)/7.))
    if i==2:alpha=(.74+.20*turf)*soft((depth+.4*irregular-1.)/11.)
    if i==0:alpha=np.maximum(alpha,.76*soft((depth+.32*irregular)/13.)*soft((35866.-Y)/40.))
    mown=np.sin((v+.43*np.sin(.018*u)+.13*irregular)*math.pi/4.2)
    comb=(np.tanh(3*mown)*3.3+np.cos(.31*v)*1.2)*turf
    wear=soft(1.-abs(v)/57)*noise(29,1.6)
    tone=noise(120,6.)+noise(36,4.)+noise(11,2.8)+noise(5,2.)+noise(1,3.)+comb+wear
    dry=noise(77,4.)+noise(18,1.6)+1.3*turf
    mat=np.dstack([111+tone+dry,127+tone+.16*dry,73+tone-.61*dry])
    if i==0:
        # Different cuts on the two grass lanes. Fade the old crossways
        # into ragged, paler edges, with small chalky areas where tugs
        # brake on the grass. Keep the shelter woods out of this mask.
        original=rng
        rng=np.random.default_rng(812778)
        moisture=noise(124,1.02)+noise(51,.74)+noise(19,.46)+noise(6,.36)
        chalk=soft((.67*moisture+.41*noise(30,1)+.23*noise(4,1)-.68)*1.8)
        # Individual mower runs. Each band has its own overlap, shade
        # and end point. Avoid carrying one sine comb from verge to verge.
        sickle=v+.19*np.sin(.026*u)+.83*np.sin(.0047*u)+noise(73,.21)
        edges=np.cumsum(rng.uniform(3.14,5.09,88)).astype("f4")
        edges-=edges[44]
        idx=np.clip(np.searchsorted(edges,sickle),1,len(edges)-1)
        shades=(rng.normal(0,1.48,len(edges))+rng.choice([1.,-1.])*np.where(np.arange(len(edges))%2,1.2,-1.2)).astype("f4")
        profile=shades[idx]
        ends=rng.uniform(-31.,90.,len(edges)).astype("f4")
        recent=soft((np.minimum(u,d-u)-ends[idx])/26.)*turf*soft(.66+noise(53,.38))
        grass=recent*cv2.GaussianBlur(profile,(3,3),.52)
        grass+=1.43*noise(8,1)+noise(2,1.53)+noise(29,1.97)
        # The general template's mowing and wear are superseded here.
        tone=tone-comb-wear
        grass+=1.38*noise(83,1.)+np.clip(noise(15,2.2)-1.91,0.,4.9)
        margin=np.exp(-((abs(v)-24.35-.2*irregular)/1.42)**2)
        straw=(8.7+7.2*chalk)*margin*soft(u+2.)*soft(d-u+2.)
        tyre=np.zeros_like(u)
        for centre,length,bias in [(44.,650.,.21),(-43.,571.,.13),(65.,635.,.04),(-65.,601.,.12)]:
            r=abs(v-centre-1.14*np.sin(.004*u+centre))
            pair=np.exp(-((r-1.28)/.73)**2)
            tyre+=(pair*6.+np.exp(-(r/4.)**2)*2.8)*soft((length-np.minimum(u,d-u))/270.+bias)
        # Wheel arcs in the turnout areas link the grass lanes to
        # the asphalt, with small breaks where healthy grass recovers.
        marks=blank()
        def pathpoint(s0,r0):
            return (-35073.9+.99567133*s0-.09294413*r0,35501.5+.09294413*s0+.99567133*r0)
        for east in [False,True]:
            for sign in [-1.,1.]:
                for _ in range(6):
                    start=rng.uniform(194.,469.)
                    width=rng.uniform(17.,39.); turn=rng.uniform(39.,117.)
                    off=rng.uniform(-.35,.35)
                    for k in [-.85,.85]:
                        pts=[]
                        for frac in np.linspace(0.,1.,18):
                            a=start+turn*frac
                            r=sign*(19.+width*(1.-(1.-frac)**2.7)+off*frac+k)
                            pts.append(pathpoint(a if east else d-a,r))
                        stroke(marks,pts,int(rng.integers(28,156)),1)
        tyre+=cv2.GaussianBlur(marks.astype("f4"),(3,3),.55)*soft(.82+noise(5,.31))*.123
        green=noise(68,3.34)+noise(15,1.67)+noise(3,2.)
        value=.49*tone+grass+11.7*chalk+4.2*moisture+tyre+straw
        mat=np.dstack([103+value+green+6.7*chalk+straw*.46,121+value+.23*green,
                       68+value-.29*green-3.8*chalk])
        rng=original
    def lay(rgb,coating):
        global mat,alpha
        a=soft(coating)
        mix=a/(a+(1.-a)*alpha+1.e-6)
        mat+=mix[:,:,None]*(rgb-mat)
        alpha=a+(1.-a)*alpha
    slab=blank()
    for mid,tag,ref,name,surface,width,pts in lines:
        if not (x-10<pts[0][0]<x+w+10 and y-h-10<pts[0][1]<y+10):continue
        if tag=='taxiway' and i==0:stroke(slab,pts,238,9 if name=='Perimeter Road' else 13)
        if tag=='apron' and pts[0]==pts[-1]:fill(slab,pts,227)
    if i==0:
        # Disused strips, interrupted by the operational concrete and grass.
        for a,b,c,e in [(-34554,35053,-33818,35760),(-34202,34785,-34659,35704)]:
            g,l,m=strip(a,b,c,e)
            weather=.70+.085*np.sin(l*1.15)+noise(45,.119)+noise(3,.096)
            weather*=.81+.19*soft((g-m*.4)/190.)
            weather+=.21*soft((abs(l)-17.)*.35)
            weather-=.10*soft((abs(l)-21.)*.74)
            weather*=.93-.34*soft((64.-np.abs(v))/20.)
            edge=rect(g,l+irregular*.22,m,22,4.)
            joints=(((g+3.17)%6.35)<.88)*4.+((l%4.7)<.87)*3.5
            slabNoise=tone*.62+2.9*np.sin(np.floor(g/6.)*.81+np.floor(l/4.91)*3.7)-joints
            expired=np.dstack([133+slabNoise,131+.93*slabNoise,117+slabNoise])
            lay(expired,edge*weather)
        for p in [[(-34520,35738),(-34317,35751),(-34397,35813),(-34502,35814)],
            [(-34631,35720),(-34572,35728),(-34566,35781),(-34637,35772)],
            [(-34918,35298),(-34875,35389),(-34647,35380),(-34591,35343),(-34566,35240),
             (-34629,35196),(-34668,35110),(-34714,35054),(-34813,35111),(-34872,35174),
             (-34845,35223),(-34885,35231)],
            [(-34117,35015),(-34060,35042),(-34107,35114),(-34176,35064)]]:fill(slab,p,224)
        for park in [[(-34302,35814),(-34239,35750),(-34164,35765),(-34172,35817)],
                     [(-34662,35701),(-34560,35716),(-34568,35748),(-34640,35734)]]:
            fill(slab,park,156)
        stroke(slab,[(-34240,35810),(-34264,35778),(-34264,35756)],214,4)
    elif i==1:
        stroke(slab,[(5386,6700),(5387,6722),(5390,6750),(5404,6790),(5430,6830)],198,4)
        stroke(slab,[(4982,6884),(5046,6814)],170,9)
        fill(slab,[(5343,6718),(5385,6726),(5380,6697),(5333,6704)],207)
    else:
        stroke(slab,[(46223,6342),(46326,6394)],200,9)
    patch=noise(14,4.4)+noise(4,3.4)+noise(1,4.9)
    joints=((X-2.9*Y)%19<.5)*7+((X+.36*Y)%6.<.45)*6
    paving=patch-joints
    if i==0:
        edge=cv2.distanceTransform(np.uint8(slab>128),cv2.DIST_L2,5)
        gravel=soft(.97-edge*.37)
        paving+=3.1*np.sign(np.sin(.18*v+.35))+4.*np.sign(np.sin(.28*u+.5))
        paving-=gravel*10.
        lay(np.dstack([135+paving,133+paving,124+paving]),slab/255.)
    else:lay(np.dstack([122+paving,121+paving,113+paving]),slab/255.)
    if i==0:
        track=rect(u,v,d,22.92,.79)
        spots=noise(49,2.7)+noise(12,3.)+noise(4,2.1)+noise(1,4.9)
        brake=np.exp(-((np.abs(v)-2.)/2.2)**2)*np.exp(-((np.minimum(u,d-u)-285.)/162.)**2)
        abrasion=np.maximum(0.,brake*(15+noise(14,4.4))-.6)
        # Laid asphalt is long rather than isotropic. Faint paver passes,
        # batches of repair work, weathered shoulders, offset touchdown
        # streaks and tugs leaving the pavement at the launch point.
        original=rng
        rng=np.random.default_rng(834371)
        stretch=lambda r: cv2.resize(rng.standard_normal((25,29),dtype='f4'),(w,h),interpolation=cv2.INTER_CUBIC)*r
        heat=stretch(2.3)+noise(31,1.6)
        lane=np.floor((v+.12)/3.814)
        laid=np.cos(2.07*lane+.14*heat)*2.75+np.sin(4.9*lane-.016*u)*1.27
        track=rect(u,v+noise(9,.05)+noise(2,.088),d,22.92,.54)
        strip=(np.abs(v)-20.57)*.73
        worn=soft(strip)*6.4
        repairs=blank()
        for _ in range(53):
            b=rng.uniform(35.,d-30.)
            a=rng.integers(-6,6)*3.814
            f=rng.uniform(4.,58.);g=rng.uniform(.83,3.63)
            def toworld(r,t):return (-35073.9+.99567133*r-.09294413*t,35501.5+.09294413*r+.99567133*t)
            pts=[toworld(b,a),toworld(b+f,a),toworld(b+f,a+g),toworld(b,a+g)]
            fill(repairs,pts,int(rng.integers(33,190)))
        rubber=blank()
        for _ in range(108):
            b=rng.normal(302.,102.);r=rng.uniform(11.,113.)
            centre=rng.normal(0,1.39);drift=rng.normal(0.,.345)
            sep=rng.uniform(.81,2.07)
            east=rng.uniform()<.44
            for k in (-1.,1.):
                pts=[toworld(b+r*s if east else d-b-r*s,centre+k*sep+drift*s) for s in (0.,.29,.65,1.)]
                stroke(rubber,pts,int(rng.integers(35,173)),1)
        trackwear=cv2.GaussianBlur(rubber,(3,3),.44)
        runway=.38*spots+heat+laid+worn-.48*abrasion-repairs/17.-trackwear/18.
        lay(np.dstack([86.+runway,86.+runway,84.+runway]),track)
        rng=original
    region=atlas[oy:oy+h,ox:ox+w]
    region[:,:,:3]=np.clip(mat,0,255).astype('u1')
    region[:,:,3]=np.uint8(np.rint(alpha*255))
    region[region[:,:,3]==0]=0
    print(t,'area',np.sum(alpha>.08),'m2',flush=True)
from MoreAirfields import extend
extend(atlas,root)
Image.fromarray(atlas).save(dst/'ClubGround.png',compress_level=6)
