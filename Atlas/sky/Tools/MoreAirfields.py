"""Author the remaining UK landing ground layers in local plan coordinates.

The 2 m layers are painted in metres before premultiplied downsampling.
Runway markings needing sub-metre detail are resolved in Elements.h instead.
"""
import json,math,cv2
import numpy as np

# x west, y north, w, h, sample pitch, u, v, OSM area id, maintained lanes
areas=[
    (-7788,-6220,736,1320,1,1568,2400,0,[
        (-7589.2,-7186.7,-7234.2,-6702.,18,True),
        (-7218.5,-6808.4,-7175.7,-6439.6,27,False)]),
    (-29216,41936,2368,1920,2,0,2400,21890655,[
        (-28996.4,40893.4,-27173.5,40836.1,45,True)]),
    (-15480,64,1600,1376,2,0,3384,123111835,[
        (-15009.4,-146.4,-14148.8,-1106.5,31,False),
        (-14931.1,-749.1,-14228.9,-268.6,30,False),
        (-14873.8,-225.,-14192.4,-369.5,30,False)]),
    (17416,-1840,1440,1472,2,832,3360,114523120,[
        (17821.1,-3090.5,18175.1,-2133.4,18,True),
        (17983.5,-2801.6,18192.4,-2236.4,23,False),
        (18099.7,-2780.4,18577.1,-2524.1,25,False),
        (18187.4,-2303.6,18615.2,-2586.9,18,False)])]

def extend(atlas,root):
    for i,(x,y,w,h,step,ox,oy,way,strips) in enumerate(areas):
        rng=np.random.default_rng(7429+i)
        X=x+.5+np.arange(w,dtype='f4')[None,:]
        Y=y-.5-np.arange(h,dtype='f4')[:,None]
        def blank():return np.zeros((h,w),'u1')
        def line(pts):return np.int32(np.rint(4*(np.array(pts)-[x,y])*[1,-1]-2))
        def fill(im,pts,v):cv2.fillPoly(im,[line(pts)],v,lineType=cv2.LINE_AA,shift=2)
        def stroke(im,pts,v,r):cv2.polylines(im,[line(pts)],False,v,r,cv2.LINE_AA,shift=2)
        def noise(n,a):
            return a*cv2.resize(rng.standard_normal((max(2,h//n),max(2,w//n)),dtype='f4'),(w,h),interpolation=cv2.INTER_CUBIC)
        def strip(x0,y0,x1,y1):
            d=math.hypot(x1-x0,y1-y0)
            c=(x1-x0)/d;s=(y1-y0)/d
            return (X-x0)*c+(Y-y0)*s,(Y-y0)*c-(X-x0)*s,d
        def soft(z):return np.clip(z,0,1)
        def rect(u,v,d,a,r):
            return soft(.5+np.minimum(np.minimum(u,d-u),a-np.abs(v))/r)
        field=blank();apron=blank();taxi=blank();lines=blank()
        county='hampshire' if i==1 else 'west-sussex'
        for mid,tag,ref,name,surface,width,pts in json.loads((root/(county+'.air.json')).read_text()):
            if way and mid==way:fill(field,pts,255)
            if not (x<pts[0][0]<x+w and y-h<pts[0][1]<y):continue
            if i==1:continue # Only the flying strip and the gliding area here.
            if tag=='taxiway' and i==3:
                stroke(taxi,pts,241,9)
                stroke(lines,pts,102,1)
            if tag=='apron' and surface!='grass' and pts[0]==pts[-1]:fill(apron,pts,226)
        if i==2:
            # OSM raceway is separate from the roads that carry active traffic.
            for mid,name,service,pts in json.loads((root/'circuit.json').read_text()):
                if pts[0]==pts[-1] or len(pts)<2:continue
                lane=6 if name=='Pit Lane' else 12
                stroke(taxi,pts,217,lane+2)
                stroke(lines,pts,161,lane+1)
                stroke(lines,pts,0,lane-1)
        u,v,d=strip(*strips[0][:4])
        if not way:
            fill(field,[(-7669,-7314),(-7599,-7362),(-7548,-7296),(-7510,-7240),
                        (-7441,-7188),(-7387,-7082),(-7355,-6941),(-7224,-6811),
                        (-7180,-6803),(-7143,-6440),(-7211,-6451),(-7249,-6641),(-7470,-6934),
                        (-7523,-7012),(-7618,-7150)],255)
        depth=cv2.distanceTransform(field,cv2.DIST_L2,5)
        jitter=noise(37,2.7)+noise(5,1.7)
        turf=rect(u,v,d,[38.,186.,58.,61.][i],11.)
        alpha=(.67+.23*turf)*soft((depth+.5*jitter-3.)/14.)
        if i==1:
            alpha*=rect(u+95,v,d+190.,228.,71.)
            # Grass gliding grid parallel to the main strip.
            alpha=np.maximum(alpha,.83*rect(u-121,v+132,1090.,74.,18.))
        if i==3:
            alpha*=soft((X-17688.)/119.)*soft((-Y-2070.)/71.)
        comb=np.tanh(np.sin((v+.28*np.sin(.017*u)+.22*jitter)*math.pi/5.2)*3.2)*2.7
        tone=noise(92,5.1)+noise(27,3.8)+noise(7,3.2)+noise(1,3.6)+comb
        dry=noise(84,4.5)+noise(23,2.7)
        mat=np.dstack([108+tone+dry,126+tone+.18*dry,73+tone-.41*dry])
        def lay(rgb,coat):
            nonlocal mat,alpha
            a=soft(coat)
            mix=a/(a+(1.-a)*alpha+1.e-6)
            mat+=mix[:,:,None]*(rgb-mat)
            alpha=a+(1.-a)*alpha
        for j,(x0,y0,x1,y1,width,hard) in enumerate(strips):
            l,r,z=strip(x0,y0,x1,y1)
            if not j and not i:l=l+110;r=r+25;z+=250
            elif hard:width+=103.
            a=rect(l,r,z,width*.5,3.2)
            mown=np.tanh(np.sin((r+.024*jitter)*math.pi/4.8)*3.4)*3.1
            g=.87*tone+dry*.38+mown
            lay(np.dstack([126+g,140+g,85+g]),.93*a)
            if not hard:
                # Paired white edge markers, kept outside the active grass.
                half=(z if i!=2 else [969.,708.,z][j])*.5
                start=(z-2*half)*[.46,.99,0.][j] if i==2 else 0.
                offset=l-start
                rside=abs(r)-width*.5-1.
                n=np.rint(offset/52.)
                boards=(np.abs(offset-52*n)<1.7)&(np.abs(rside)<1.12)&(n>0)&(n*52<half*2-10.)
                threshold=(np.abs(np.abs(offset-half)-half)<1.6)&(np.abs(rside)<4.2)
                lay([219,219,198],(boards|threshold)*.9)
        joint=noise(17,3.7)+noise(5,3.3)+noise(1,4.8)
        slab=joint-(((X-.36*Y)%6.<.42)*5+((Y+.36*X)%10.<.5)*6)
        lay(np.dstack([124+slab,124+slab,118+slab]),apron/255.)
        lay(np.dstack([91+joint,93+joint,92+joint]),taxi/255.)
        lay([211,202,168] if i==2 else [208,161,68],lines/255.)
        if strips[0][-1]:
            width=strips[0][-2]
            a=rect(u,v,d,width*.5,.78)
            wear=abs(v)>width*.5-2.
            rubber=np.exp(-((abs(v)-1.8)/1.93)**2)*np.exp(-((np.minimum(u,d-u)-137.)/91.)**2)
            mix=joint+noise(36,2.8)+wear*4.-rubber*11.-((u+7.)%35<.9)*3.
            lay(np.dstack([89+mix,91+mix,89+mix]),a)
        size=(w//step,h//step)
        def down(a):return cv2.resize(a,size,interpolation=cv2.INTER_AREA)
        area=atlas[oy:oy+size[1],ox:ox+size[0]]
        assert not np.any(area)
        a=down(alpha)
        area[:,:,:3]=np.uint8(np.clip(down(mat*alpha[:,:,None])/np.maximum(a[:,:,None],.00001),0,255))
        area[:,:,3]=np.uint8(np.rint(255*a))
        area[area[:,:,3]==0]=0
        print(('LEC','Odiham','Goodwood','Shoreham')[i],np.sum(alpha>.08),'m2',flush=True)

