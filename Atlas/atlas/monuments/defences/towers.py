"""Dominant tower silhouettes. Plan and elevations from side samples of
the survey, open inner courts and separate merlons where the scale allows.
"""
from .stone import *
def register(f,p,north=True):
    x,y=p.centroid.coords[0]
    x=floor(x)+.5;y=floor(y)+.5
    def rim(r,bins=40):
        i=tau*np.arange(bins)/bins
        return np.array([r*np.cos(i),r*np.sin(i)]).T
    # Find the ring of upper returns, not simply the tallest point,
    # which might be a bartizan, stair turret or battlement.
    v=np.mgrid[-7:7.1:.5,-7:7.1:.5].reshape(2,-1).T
    choices=v+np.array([x,y])
    def sample(p):
        u=(p-[f.x,f.y]).astype(int)
        return f.h[u[...,1],u[...,0]]
    best=-1e3;about=0.
    for r in np.arange(4.4,7.46,.35):
        z=sample(choices[:,None,:]+rim(r-.92))
        inside=sample(choices[:,None,:]+rim(r*.37))
        outside=sample(choices[:,None,:]+rim(r+.89))
        score=(np.minimum(z,24.).mean(1)+6.2*np.mean(z>11.,axis=1)+
               2.*np.mean(z>17.,axis=1)-np.minimum(outside,21.).mean(1)*.52-
               np.minimum(inside,21.).mean(1)*.13-.041*np.sum(v*v,axis=1))
        j=np.argmax(score)
        if score[j]>best:
            best=score[j];centre=choices[j,:].copy();about=float(r)
    return tuple(centre),about,float(best)
def ring(c,r,sides=28,a=0.):
    return sh.Polygon([(c[0]+r*cos(a+tau*j/sides),c[1]+r*sin(a+tau*j/sides))for j in range(sides)])
def roundel(m,f,c,r,top,wallcol=NORTH,rubble=False,roofless=True,teeth=True,sentry=False,lo=None):
    n=28 if r>4.2 else 18
    if lo is None:lo=f.floor(c)
    def pt(t,offset=0.):return c[0]+(r+offset)*cos(t),c[1]+(r+offset)*sin(t)
    # A slightly battered weathered stone plinth and coping.
    lip=max(1.54,top-lo)
    minZ=min([lo,*[f.floor(pt(tau*i/n)) for i in range(n)]])-4.7
    def course(z0,r0,z1,r1,color,lod=LOCAL):
        frustum(m,c,r0,z0,z1,r1,color,None,FLINT,lod,n)
    r2=max(r*.41,r-2.35)
    main=ring(c,r,n)
    inner=ring(c,r2,n)
    plinth=lo+min(3.82,.24*lip)
    course(minZ,r+.91,plinth,r+.05,tone(wallcol,.85),FAR)
    course(plinth-.22,r+.08,top-.61,r,wallcol,FAR)
    course(plinth-.15,r+.19,plinth+.12,r+.16,tone(wallcol,1.16))
    course(top-.86,r+.03,top-.61,r+.24,tone(wallcol,.86))
    course(top-.63,r+.21,top+.04,r+.21,tone(wallcol,1.03),FAR)
    crown=ring(c,r+.21,n)
    if roofless:
        innerpts=list(inner.exterior.coords)
        for a,b in zip(innerpts,innerpts[1:]):m.wall(b,a,lo-1.9,top+.04,tone(wallcol,.71),FLINT,FAR)
        m.plate(crown.difference(inner),top+.04,tone(wallcol,1.08),FLINT,FAR)
        m.plate(inner,lo+1.1,tone(wallcol,.68),FLINT,LOCAL)
    else:
        m.plate(crown,top+.04,LEAD,TAR,FAR)
    if teeth:
        count=max(8,round(tau*r/2.32))
        for i in range(count):
            ang=tau*i/count
            j=stable(c,i)
            if rubble and j>.72:continue
            a,b=pt(ang-.23*tau/count,.17),pt(ang+.23*tau/count,.17)
            high=top+(.61 if rubble else .99)+.12*j
            band(m,a,b,(top-.15,)*2,(high,high-.01),.58,tone(wallcol,1.04),tone(wallcol,1.16))
    steps=max(1,min(4,int((top-lo)/5.2)))
    for level in range(steps):
        count=max(5,int(tau*r/5.2))
        for i in range(count):
            theta=tau*(i+.29*(level%2))/count
            x,y=pt(theta,.122)
            def slot(v,u):return (x-v*sin(theta)-u*cos(theta),y+v*cos(theta)-u*sin(theta))
            high=top-2.67-level*4.81
            if high<lo+2.56:continue
            large=level<2 and stable(c,i+.37*level)>.58 and r>4.76
            aperture(m,slot,0,high-1.65,1.17 if large else .34,1.78,wallcol,large,large)
    if sentry:
        # Upper open stair turret adjoining the walk.
        a=sentry
        ctr=pt(a,-.72)
        rr=min(2.19,r*.33)
        height0=top+3.92
        frustum(m,ctr,rr,top-.95,height0,rr,wallcol,STONE,FLINT,FAR,14)
        frustum(m,ctr,rr*1.06,height0-.25,height0+.12,rr*1.09,STONE,LEAD,FLINT,LOCAL,14)
        for k in range(7):
            p=(ctr[0]+rr*.91*cos(k*tau/7),ctr[1]+rr*.91*sin(k*tau/7))
            low_box(m,quad(p,k*tau/7,.51,.87),height0,height0+.74,wallcol,STONE)
    for i in range(12):
        a=pt(i*tau/12,-.845);b=pt((i+1)*tau/12,-.845)
        m.segment(a,b,2.3,minZ,top+.46,SOLID)
    m.mask(*c,0,2*r+3,2*r+3,minZ,top+1.3,TREE|ROOF)
def check(f,rows):
    for entry in rows:
        if entry['structural_class']!='tower':continue
        p=entry['geometry'];centre,r,score=register(f,p)
        g,d=f.sample(ring(centre,r).difference(ring(centre,r*.51)))
        print(entry['name'],np.round(centre,1),round(r,1),np.round([f.floor(centre),*np.percentile(d,[25,60,85,97])],1))
if __name__=='__main__':
    from .relief import connect,elements
    db=connect()
    rows=elements(db,'w52467063');f=Field(rows);check(f,rows)

