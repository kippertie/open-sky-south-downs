"""Assemble and verify the coastal fortifications and Welsh monuments."""
from .batteries import *
from .wales import caernarfon,clear_plan,raglan
from .relief import connect,elements
from ..region import verify
from ..land import District
from ...towns.catalogue import get,iter_bbox
import time,json,argparse
DEST=SRC/'monuments/defences'

def add(m,f,rows,key):
    if key=='w70264991':return caernarfon(m,f,rows)
    if key=='r1721074':return raglan(m,f,rows)
    if key=='w52467063':return conwy(m,f,rows)
    if key in ('w70264991','w117407449','r1721074','w138704315','w350627267','r1420592'):return deep(m,f,rows,key)
    if key=='r3851561':return hurst(m,f,rows)
    if key in ('w10524564','r16431','w147476398','w108538775'):return tudor(m,f,rows,key)
    if key=='r14064570':
        q=rows[0]['geometry']
        p=sh.Polygon(q.coords)
        assert p.is_valid and p.area<q.length*3.6
        town(m,f,p,NORTH);return p
    return south(m,f,rows,key)
def build(args):
    db=connect();d=District();m=Model()
    sites=[dict(v)for v in db.execute('select * from sites order by northing')]
    denbigh=get(d.db,'r1420592')
    sites.append(dict(uid=denbigh.uid,name=denbigh.name))
    omitted=set();audits=[]
    for item in sites:
        k=item['uid']
        if args.only and k not in args.only:continue
        if k==denbigh.uid:
            rows=[dict(uid=k,geometry=denbigh.footprint,structural_class='main_structure',geometry_role='footprint')]
        else:rows=elements(db,k)
        before=m.tris.copy();cnt=m.forms
        f=Field(rows)
        occupied=add(m,f,rows,k)
        if k in ('w52467063','w117407449','r1420592','w350627267','w70264991','r16431','w147476398','w10524564'):
            clear_plan(m,sh.convex_hull(occupied),extra=.94)
        if k=='r3851561':clear_plan(m,occupied,extra=2.23)
        omitted.add(k)
        omitted.update(q['uid']for q in rows)
        # Remove the general castle extrusions alongside measured walls.
        # A church, school, light or dwelling inside a walled town remains.
        protected=occupied.buffer(3.8,quad_segs=2)
        for t in iter_bbox(d.db,protected.bounds,include_settlements=False):
            if t.kind not in ('fort','castle','castle_gate','ruined_castle','castle_keep','tower_house','tower','historical_tower','gate','ruin','historic_building'):continue
            if protected.covers(Point(t.easting,t.northing)):omitted.add(t.uid)
        costs=[b-a for a,b in zip(before,m.tris)]
        assert sum(costs)>0,(k,rows[0]['structural_class'])
        plan=occupied.centroid
        audits.append(dict(id=k,name=item['name'],parts=len(rows),xy=[round(plan.x),round(plan.y)],masks=m.forms-cnt,cost=costs))
        print(k,item['name'],len(rows),'parts',costs,m.forms-cnt,'contacts',flush=True)
    dest=args.out;dest.mkdir(parents=True,exist_ok=True)
    m.save(dest)
    print(verify(dest/'Index.bin'))
    (dest/'exclude.json').write_text(json.dumps(sorted(omitted)))
    (dest/'audit.json').write_text(json.dumps(audits,indent=1))
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--only',nargs='+')
    p.add_argument('--out',type=Path,default=DEST)
    build(p.parse_args())

