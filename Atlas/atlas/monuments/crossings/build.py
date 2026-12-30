"""Assemble named and further well-supported crossings for the landmark index."""
from .special import *
from ..region import verify
from ..land import District
from ...terrain import full
import argparse,json,time,collections
TOWNS=SRC/'towns'
def selected():
    items=json.loads((TOWNS/'crossing-landmarks.json').read_text())['crossings']
    return [v['uid'] for v in items]+['w99471691','w250823337','w52472570','r7617388','w533189646']
class Builder:
    def __init__(self):
        self.db=records.connect(TOWNS/'crossings.sqlite3')
        self.profiles=records.connect_profiles(TOWNS/'crossing-profiles.sqlite3')
        self.district=District()
        self.m=Model();self.audit=[];self.seen=collections.defaultdict(list)
        self.extra=set()
    def record(self,b,before):
        p=b.t.main_axis
        # Deduplicate source ways for the same physical crossing. Preserve
        # separate mapped road and rail bridges over the same watercourse.
        inflated=p.buffer(b.W*.5+1.,cap_style='flat')
        for k in self.squares(inflated):self.seen[k].append(inflated)
        self.audit.append(dict(uid=b.id,name=b.name,major=b.major,mode='aqueduct' if b.aqua else 'rail' if b.rail else 'foot' if b.walk else 'road',
            m=round(b.L,1),x=round(b.t.easting),y=round(b.t.northing),w=round(b.W,2),
            cost=[n-k for n,k in zip(self.m.tris,before)],end=[list(b.pt(0.)),list(b.pt(b.L))]))
    @staticmethod
    def squares(g):
        x,y,r,t=g.bounds
        for i in range(int(x//1200),int(r//1200)+1):
            for j in range(int(y//1200),int(t//1200)+1):yield i,j
    def overlap(self,t):
        p=t.main_axis;seen=set()
        for k in self.squares(p):
            for q in self.seen.get(k,()):
                if id(q) in seen:continue
                seen.add(id(q))
                if p.intersection(q).length>p.length*.44:return True
        return False
    def special(self,ids):
        for uid in ids:
            t=records.get(self.db,uid)
            if not t:raise KeyError(uid)
            b=Run(t,self.profiles,True)
            print(uid,t.name,t.length_m,flush=True)
            start=self.m.tris.copy()
            bespoke(self.m,b)
            self.record(b,start)
            if t.name=='Tower Bridge':
                q=t.main_axis.buffer(24.)
                rows=self.district.db.execute("select uid,easting,northing from feature where easting between ? and ? and northing between ? and ?",(533595,533761,180095,180440))
                for k,x,y in rows:
                    if q.contains(sh.Point(x,y)):self.extra.add(k)
    def ordinary(self,omit):
        skipped=collections.Counter()
        for t in records.iter_bbox(self.db,(65700,-3600,702500,1008500),min_priority=3):
            x,y=t.easting,t.northing
            if t.uid in omit:continue
            low,high,traffic=self.district.interest(x,y)
            length=t.length_m
            if length>2700 or length<93 or (length<(147 if low>.55 else 218)and t.design not in ('arch','viaduct','truss')):continue
            if t.design not in ('arch','viaduct','unspecified','beam','box_girder','truss'):continue
            if x<66500 or y<1200 or y>1004500 or block(x,y) not in full:continue
            if 460000<x<568000 and 91800<y<132000 or 460000<x<488800 and 132000<y<152400:continue
            if t.width_m<2. and length<210:continue
            if t.width_m>48. or not {'road','rail','path'}&set(t.modes):continue
            if self.overlap(t):skipped['overlap']+=1;continue
            if t.outline is None and t.design=='unspecified' and length<191.:continue
            if low<.29 and high<.45 and traffic<2 and length<240:continue
            if t.main_axis.geom_type!='LineString' or lens(t.main_axis.coords[0],t.main_axis.coords[-1])<.88*length:continue
            b=Run(t,self.profiles)
            if not b.ok:skipped['profile']+=1;continue
            if b.L<75:continue
            if max(abs(np.diff(np.unwrap(np.arctan2(b.dy,b.dx)))))>.21:continue
            # Retain the local legacy short span where the support pattern
            # or the approaches would be more speculative than the old fit.
            if min(b.clear(0),b.clear(length))<-6 or max(b.clear(0),b.clear(length))>7.8:continue
            raw=np.array(b.z)-np.array(b.g)
            if np.percentile(raw,68)<3.65:continue
            start=self.m.tris.copy()
            masonry=t.design in ('arch','viaduct')and (b.rail or (t.material and t.material in ('brick','stone','masonry')))and t.material not in ('steel','metal','concrete')
            if masonry and b.W<17 and np.median(raw)>6.1:
                col=(150,93,72) if t.material=='brick' or (not t.material and 370000<x<590000 and y<425000) else (151,146,136)
                tile=BRICK if col[1]==93 else FLINT
                n=clamp(round(length/clamp(float(np.median(raw))*1.11,11.8,24.)),3,67)
                deck(self.m,b,col,solid=True)
                tunnels(self.m,b,n,col,top=b.deck+.63,trim=False,material=tile)
            else:
                deck(self.m,b,(141,146,140))
                spacing=clamp(max(19,b.W*2.5),19.,59.)
                girder(self.m,b,spacing)
                if t.design=='truss':lattice(self.m,b,0,b.L,-b.W*.5,b.W*.5,-1.,3.63,STEEL,7.2,gauge=.34)
            for i in (0,1):abutment(self.m,b,i)
            self.record(b,start)
            if len(self.audit)%100==0:print('Crossings',len(self.audit),self.m.tris,flush=True)
        print('Retained earlier spans',dict(skipped),flush=True)
    def save(self,dst):
        dst.mkdir(exist_ok=True,parents=True)
        self.m.save(dst)
        (dst/'audit.json').write_text(json.dumps(self.audit,separators=(',',':')))
        (dst/'exclude.json').write_text(json.dumps(sorted(self.extra)))
        print('Verified',len(self.audit),'crossings',round(sum(q['m']for q in self.audit)/1e3,1),'km',verify(dst/'Index.bin'))
def run():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument('--major',action='store_true');a.add_argument('--only',nargs='+')
    a.add_argument('--output',type=Path)
    args=a.parse_args()
    t=time.monotonic()
    dst=args.output or SRC/'monuments'/('spans' if not args.major else 'major')
    b=Builder();ids=args.only or selected()
    b.special(ids)
    if not args.major:b.ordinary(ids)
    b.save(dst)
    print('elapsed',round(time.monotonic()-t,2),'s')
if __name__=='__main__':run()
