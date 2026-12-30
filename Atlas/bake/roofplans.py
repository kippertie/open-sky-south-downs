"""Decompose larger, non-rectangular OS footprints in their own local axes.
A compact plan stays a single roof. Courtyard voids, wings, and indents are
resolved by partitioning projected occupancy into connected roof bays."""
import cv2, numpy as np,shapely as sh,math,struct,collections

def divide(g,x,y,length,width,azimuth):
    cs=math.cos(azimuth);sn=math.sin(azimuth)
    # Approximately 1.5 m cells. Limit work on very large buildings.
    nx=min(480,math.ceil(length/1.5));ny=min(480,math.ceil(width/1.5))
    if nx<3 or ny<3 or length>1800 or width>1800:return
    da,db=length/nx,width/ny
    a=np.zeros((ny,nx),'u1')
    pts=[]
    for part in sh.get_parts(g):
        if part.geom_type!='Polygon':continue
        for ring in sh.get_rings(part):
            px,py=(sh.get_coordinates(ring)-[x,y]).T
            pts.append(np.rint(np.column_stack(((cs*px+sn*py+.5*length)/da-.5,(-sn*px+cs*py+.5*width)/db-.5))*32).astype('i4'))
    if not pts:return
    cv2.fillPoly(a,pts,1,shift=5)
    def split(first,last,start,stop,depth=0):
        r=a[start:stop,first:last]
        i,j,w,h=cv2.boundingRect(r)
        if min(w,h)<2 or max(w,h)<4:return
        first+=i;start+=j;last=first+w;stop=start+h
        r=a[start:stop,first:last];count=cv2.countNonZero(r);n=w*h
        if count*da*db<28:return
        fill=count/n
        # A short cut should account for a real court or wing, not
        # rasterisation of the wall edge. Prefer the longest useful run.
        needs=w*da>207 or h*db>207 or min(w*da,h*db)>97
        score=None;best=-1
        if depth<6 and (needs or (fill<.865 and n>68)):
            for dim,k,m,step in ((0,w,h,da),(1,h,w,db)):
                if k<7:continue
                vals=np.cumsum(r.sum(axis=dim,dtype='i4'),dtype='f8')[2:k-3]
                sizes=np.arange(3,k-2)*m
                sep=(vals-count*sizes/n)**2*n/(sizes*(n-sizes))
                cut=3+int(np.argmax(sep))
                gain=sep[cut-3]
                if needs and k*step>=max(w*da,h*db)-.01:
                    if gain<.015*n:cut=k//2
                    gain+=n
                if gain>best:best=gain;score=(dim,cut)
        if score and best>max(3.3,.009*n):
            d,c=score
            if not d:
                yield from split(first,first+c,start,stop,depth+1)
                yield from split(first+c,last,start,stop,depth+1)
            else:
                yield from split(first,last,start,start+c,depth+1)
                yield from split(first,last,start+c,stop,depth+1)
            return
        if fill<.42:return
        u=(first+.5*w)*da-length*.5;v=(start+.5*h)*db-width*.5
        l=w*da*min(.997,math.sqrt(fill)+.024)
        b=h*db*min(.997,math.sqrt(fill)+.024)
        angle=azimuth
        if l<b:
            l,b=b,l;angle+=math.pi/2
            if angle>math.pi:angle-=math.pi
        if l>209 or b>98 or b<2.6:return
        yield x+u*cs-v*sn,y+u*sn+v*cs,l,b,angle
    yield from split(0,nx,0,ny)

def plans(bld,X,Y,axes):
    homes=collections.defaultdict(bytearray)
    area=sh.area(bld)
    bld=bld[area>27.];area=area[area>27.]
    if not len(bld):return homes
    xy,L,B,a=axes(bld)
    fill=area/np.maximum(.01,L*B)
    scale=np.clip(np.sqrt(fill),.68,.985)
    points=sh.points(xy)
    density=np.bincount(sh.STRtree(points).query(points,predicate='dwithin',distance=85)[0],minlength=len(xy))
    urban=(density>=13)
    def put(x,y,l,b,r,town):
        if not (X<=x<X+12000 and Y<=y<Y+12000 and 2.6<=b<=98 and l<=209):return
        use=0
        if l*b>425 and b>10.5:use=3 if town or (b>30 and l>60) else 1
        elif l>24 and b<14:use=7
        i=int((x-X)//600)+20*int((y-Y)//600)
        homes[i].extend(struct.pack('<HHhHHB',min(59999,round((x-X)%600*100)),min(59999,round((y-Y)%600*100)),round(r*1e4),round(l*100),round(b*100),use))
    for j,((x,y),l,b,r,s,c,town) in enumerate(zip(xy,L,B,a,scale,fill,urban)):
        if l*s>209 or b*s>98 or (c<.819 and l*b>302 and b>7):
            for q in divide(bld[j],x,y,l,b,r):put(*q,town)
        else:put(x,y,l*s,b*s,r,town)
    return homes
