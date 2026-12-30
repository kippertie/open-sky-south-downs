"""Find residual common roof plans which straddle several mapped huts."""
from .survey import *
from ...houses.holiday.coverage import candidates_at,rectangles
from collections import defaultdict
from ...houses.pack import DEST

def audit(data,root=DEST):
    plans=defaultdict(list)
    for h in data:plans[block(h.x,h.y)].append(h)
    output=[]
    seen=set()
    count=Counter()
    for (x,y),group in plans.items():
        a=np.array([[h.x,h.y,h.r,h.l,h.w] for h in group])
        polys=rectangles(a)
        expanded=a.copy();expanded[:,3:5]+=1.4
        b=candidates_at(root,x,y,polys)
        b=b[(b[:,0]>=x-140)&(b[:,0]<=x+12140)&(b[:,1]>=y-140)&(b[:,1]<=y+12140)]
        if not len(b):continue
        boxes=rectangles(b)
        i,j=sh.STRtree(boxes).query(polys,predicate='intersects')
        overlap=sh.area(sh.intersection(polys[i],boxes[j]))
        match=np.bincount(j,weights=overlap,minlength=len(b))/np.maximum(sh.area(boxes),1)
        hits=np.bincount(j[overlap>sh.area(polys[i])*.35],minlength=len(b))
        ix=np.flatnonzero((hits>0)|(match>.18))
        if not len(ix):continue
        covered=sh.STRtree(rectangles(expanded)).query(sh.points(b[ix,:2]),predicate='intersects')[0]
        skip=set(ix[covered].tolist())
        for k in ix:
            key=(float(b[k,0]),float(b[k,1]))
            if key in seen:continue
            seen.add(key)
            if k in skip:count['covered']+=1;continue
            count['overlap']+=1
            if match[k]>.34 and hits[k]>=2:count['grouped']+=1
            output.append([*b[k,:7].tolist(),round(float(match[k]),3),int(hits[k])])
    return sorted(output,key=lambda v:(-v[-2],-v[-1])),count

def separate(data,stats,root=DEST):
    # A hut at an end of a terrace may be only a tiny fraction of the
    # neighbouring building, but most of the hut can still be inside it.
    # Remove that hut, not the neighbour. Re-check after removing a mask.
    for iteration in range(5):
        output,counts=audit(data,root)
        if not output:
            stats['covered']=counts['covered']
            return data
        boxes=rectangles(np.asarray(output,float))
        huts=rectangles(np.array([[h.x,h.y,h.r,h.l,h.w] for h in data]))
        i,j=sh.STRtree(huts).query(boxes,predicate='intersects')
        overlap=sh.area(sh.intersection(boxes[i],huts[j]))
        skip=set(j[overlap>sh.area(huts[j])*.23].tolist())
        if not skip:
            stats['light_contacts']=int(len(output))
            return data
        stats['blocked_by_neighbour']+=len(skip)
        data=[h for k,h in enumerate(data) if k not in skip]
    raise ValueError('Unresolved beach hut overlap')

if __name__=='__main__':
    import sys
    target='fronts_final.json' if '--final' in sys.argv else 'fronts.json'
    data=[Hut(**r)for r in json.loads((SRC/'roofs/holiday'/target).read_bytes())]
    output,counts=audit(data)
    (SRC/'roofs/holiday/overlap.json').write_text(json.dumps(output))
    print(counts)
    for row in output[:18]:print(*(round(a,2)for a in row))
