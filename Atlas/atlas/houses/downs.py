"""Refit the original South Downs without moving the hand-authored drives.
Input is the authoritative Ridge.bin database. Its indices, bespoke roofs,
airfield fittings, road and path records survive unchanged. Replace only
ordinary domestic rectangles and explicit terraces. For a wide building
with no corroborating evidence keep a single dwelling.
"""
from .pack import *
from . import premises
from .reconcile import separate,register
from ..terrain import OLD,rect,intersects
from .read_roofs import read
from .masses import units,normal
record0=struct.Struct('<I5f6BH3B')
def legacy_items():
    buf=(OLD/'Ridge.bin').read_bytes()
    assert buf[:8]==b'RDGE2601'
    n=struct.unpack_from('<I',buf,12)[0]
    original=[]
    for i,(x,y,u,v,l,w,use,style)in enumerate(struct.iter_unpack('<IIhhHHBB',buf[-18*n:])):
        q=Bay(502000+x*.01,108000+y*.01,atan2(v,u),l*.01,w*.01,use,0,0,(0,style&7,0,0,style>>3,0,0))
        original.append(q)
    return original
def blockwise(x,y,base):
    stats=collections.Counter()
    ids=[i for i,q in enumerate(base) if x<=q.x<x+12000 and y<=q.y<y+12000]
    if not ids:return {},stats
    survey=Surface(x,y,True)
    boxes=sh.polygons([base[i].corners()for i in ids])
    xy=shapely_pts=np.array([[base[i].x,base[i].y]for i in ids])
    osml,meta=read(x,y)
    linked=np.full(len(ids),-1,int)
    a,b=sh.STRtree(osml).query(boxes,predicate='intersects')
    if len(a):
        overlap=sh.area(sh.intersection(boxes[a],osml[b]))
        sim=overlap/np.maximum(.01,sh.area(boxes[a])+sh.area(osml[b])-overlap)
        for j in np.argsort(sim):
            if sim[j]>.52:linked[a[j]]=b[j]
    hints=np.zeros((len(ids),7),'u1')
    hints[:,0]=1
    hints[linked>=0]=meta[linked[linked>=0]]
    points=match_points(boxes,x,y)
    # Exact coincident walls are uncommon after quantisation. The
    # original OSM outlines retain them before oriented box fitting.
    joints={}
    if len(osml):
        p=sh.get_coordinates(sh.centroid(osml))
        links=shared(osml,meta,p,sh.area(osml))
        for i,n in enumerate(linked):
            if int(n) in links:joints[i]=links[int(n)]
    homes=[];owner={};fixed=set()
    for j,i in enumerate(ids):
        old=base[i];l,w=old.l,old.w
        if old.use not in (0,7) or (old.x-512820.1)**2+(old.y-113688.57)**2<85 or min(l,w)<2.85:
            fixed.add(i);continue
        tags=hints[j].tolist()
        if old.use==7:tags[0]=7
        if old.meta[1]:tags[1]=old.meta[1]
        if old.meta[4]:tags[4]=old.meta[4]
        if tags[0]in (11,12,13,14,15,16,17,18):
            # Maintain the established stock uses at the reference site.
            tags[0]=1
        A=(l,w,old.angle)
        candidates=list(fit(boxes[j],xy[j],A,l*w,tags,points.get(j,[]),joints.get(j,[]),True,survey,stats))
        candidates=[a for a in candidates if a.l>=2.1 and a.w>=2.1 and
                    502000<a.x<526000 and 108000<a.y<117000]
        if not candidates:
            replacement=Bay(old.x,old.y,old.angle,l,w,0,FITTED,seed(old.x,old.y)or 1,tags)
            candidates=[replacement]
        for t in candidates:
            owner[id(t)]=i
            homes.append(t)
    # Do not translate the geometry relative to existing bespoke gardens.
    # Use the original survey for the eave and ridge measurements.
    from . import ridgelines
    from .passages import resolve
    homes=resolve(homes,survey,stats,owner)
    ridgelines.orient(homes,survey,stats)
    profiles(homes,survey,stats)
    ridgelines.transverse(homes,survey,stats)
    ridgelines.common(homes,survey,stats)
    by_id=collections.defaultdict(list)
    for t in homes:
        if t.use>=0:by_id[owner[id(t)]].append(t)
    stats['amended']=len(by_id);stats['total']=sum(map(len,by_id.values()))
    stats['original_long']=sum(base[i].l>=14 and base[i].w<14 for i in by_id)
    stats['multiple']=sum(len(q)>1 for q in by_id.values())
    stats['joined']=sum(bool(q.flags&ATTACHED)for p in by_id.values()for q in p)
    print(x,y,dict(stats),flush=True)
    return by_id,stats
def run(dest):
    src=legacy_items()
    changes={};tot=collections.Counter()
    for x,y in sorted(legacy):
        if not intersects(rect((x,y)),(502000,108000,526000,117000)):continue
        q,m=blockwise(x,y,src)
        changes.update(q);tot.update(m)
    assert 10500<=len(changes)<=16000
    out=bytearray(struct.pack('<8sII',b'OSRIDG02',len(src),tot['total']))
    for i,parts in sorted(changes.items()):
        for t in parts:
            k,floors,_,_,shape,wall,cover=t.meta
            out.extend(record0.pack(i,t.x-502000,t.y-108000,t.angle,t.l,t.w,t.flags,t.h,t.rise,wall,cover,shape,t.family,k,t.use,floors if 1<=floors<=7 and not t.flags&ANNEX else 0))
    dest.mkdir(exist_ok=True,parents=True)
    write(dest/'Downs.bin',out)
    print('Downs',len(out),record0.size,dict(tot))
if __name__=='__main__':
    import sys
    run(ROOT/'stage/Houses'if '--trial'in sys.argv else DEST)
