"""Small repeatable sample spanning all types and the Downs approaches."""
from .fit import *
from math import radians,degrees
from ...houses.holiday.coverage import unpack
def cameras(final=False):
    d=json.loads((STORE/('fits.json'if final else 'fits_trial.json')).read_text())
    root=ROOT/('pack'if final else 'stage')/'Houses'
    rows=[Site(**v)for v in d['records']]
    rows=[s for s in rows if (root/('%d_%d.roof'%block(s.x,s.y))).exists()]
    tree=cKDTree([(s.x,s.y)for s in rows])
    opts=[(s,len(tree.query_ball_point((s.x,s.y),69.)))for s in rows]
    keys=[]
    for cat,k,n in [('grain_silo',0,4),('grain_silo',1,3),('silage_bunker',1,5),('silage_bunker',0,3),('farm_tank',0,2)]:
        q=[(s,c)for s,c in opts if s.kind==cat and s.use==k]
        for s,c in sorted(q,key=lambda q:(-min(q[1],7),-q[0].measured,hypot(q[0].x-466000,q[0].y-140000))):
            if any(hypot(s.x-v.x,s.y-v.y)<245 for v in keys):continue
            keys.append(s);n-=1
            if not n:break
    cams=[]
    for i,s in enumerate(keys):
        p=oriented((s.x,s.y),s.a)
        run=19+max(s.length,s.width)*.94
        if s.kind=='silage_bunker':
            x,y=p(-run*.922,(1 if i%2 else -1)*run*.42)
            h=run*.409
        else:
            # Prefer an open line of sight over neighbouring storage roofs.
            places=[]
            a=np.asarray([*unpack(root/('%d_%d.roof'%block(s.x,s.y)))])
            near=a[np.linalg.norm(a[:,:2]-[s.x,s.y],axis=1)<110]
            units=sh.STRtree(rectangles(near))if len(near)else None
            for j in range(20):
                d=tau*j/20+.07
                u,v=cos(d),sin(d)
                ray=sh.LineString([p(u*run,v*run),p(u*4.,v*4.)])
                n=len(units.query(ray.buffer(1.28),predicate='intersects')) if units is not None else 0
                gaps=sum(len(tree.query_ball_point(p(u*t,v*t),3.65)) for t in np.arange(5,run,2.34))
                x,y=p(u*run,v*run)
                places.append((n*3+gaps+(y-s.y)/run*.41,x,y))
            _,x,y=min(places)
            h=run*.242+s.height*.394
        cams.append((f'Yard{i}',x,y,h,run,s,i))
    data=evaluate([(x,y)for name,x,y,*_ in cams])
    for (name,x,y,h,run,s,i),d in zip(cams,data):
        pitch=degrees(atan2(s.base+s.height*.49-max(0.,d['z'])-h,run))
        yaw=degrees(atan2(s.x-x,s.y-y))%360.
        print(f'{name} {x:.2f} {y:.2f} {h:.2f} {yaw:.3f} {pitch:.2f} 63 1680 {175+i} {10.45 if i%3 else 14.52}')
if __name__=='__main__':cameras()
