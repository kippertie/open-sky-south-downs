"""Check all selected pairs, preserve the base survey inventory and
identify every 12 km block touched by the native update or its apron."""
from pathlib import Path
import json,sys
from collections import Counter,defaultdict
from audit import pair_id,header_issues
from native_infill import merge
sys.path.insert(0,str(Path(__file__).resolve().parents[2]))
from atlas.terrain import SRC,full,name,stamp,write,intersects,scottish
root=SRC/'scotland'
batch=root/'flight'
def main():
    order=(batch/'paired.txt').read_text().split()
    assert order and len(set(order))==len(order)
    inv=json.loads((batch/'footprints.json').read_bytes())
    rec={e['key']:e for e in inv}
    missing=[x for x in order if x not in rec]
    if missing:raise RuntimeError((len(missing),missing[:4]))
    assert len(order)==len(rec)
    by=defaultdict(list)
    for r in rec.values():
        assert r['path'].startswith('native/') and r['metre']<1.01
        by[pair_id(r)].append(r['kind'])
    assert all(sorted(items)==['dsm','dtm']for items in by.values())
    # The merge operation is resumable if interrupted between input files.
    local=[q for q in inv if (batch/q['path']).exists()]
    for q in inv:
        p=batch/q['path']
        if not p.is_file():p=root/q['path']
        if p.stat().st_size!=q['bytes']:raise IOError(p)
    issues=header_issues(batch,local)
    if issues:raise ValueError(str(issues)[:460])
    original=root/'base-survey.json'
    if not original.exists():write(original,(root/'footprints.json').read_bytes())
    if local:merge(root,batch)
    add=set(order)
    old=json.loads(original.read_bytes())
    new=json.loads((root/'footprints.json').read_bytes())
    assert len(new)>=len(old) and len(new)<=len(old)+len(inv)
    fine={q['key'] for q in new if q['path'].startswith('native/')}
    assert not add-fine
    before=[v['bounds'] for v in old if v['kind']=='dtm' and v['native_metre']==1 and 0<abs(v['metre']-1)<.0001]
    selected=[v['bounds']for v in inv if v['kind']=='dtm']
    def blocks(bounds):
        return {name(i,j)for i,j in full if any(intersects(b,(i-270,j-270,i+12270,j+12270))for b in bounds)}
    extra=blocks(selected);corrections=blocks(before)
    # Precision on either side of 1 m can reorder two phases covering
    # the same site. A newly preferred *existing* survey must invalidate
    # its neighbours even when neither raster was newly downloaded.
    keys=extra|corrections
    original_order=[p['dtm'] for p in scottish(False) if p['dtm']['metre']<=1]
    final_order=[p['dtm'] for p in scottish() if p['dtm']['metre']<=1]
    for i,j in full:
        def paths(data):
            edge=(i-270,j-270,i+12270,j+12270)
            return [q['path'] for q in data if intersects(q['bounds'],edge)]
        if paths(original_order)!=paths(final_order):keys.add(name(i,j))
    assert set(order)<={k for p in scottish()for k in [p['dtm']['key'],p['dsm']['key']]}
    write(SRC/'metrics/complete/scotland.list',('\n'.join(sorted(keys))+'\n').encode())
    stamp('Scottish inputs',len(before),'nominal',len(by),'new pairs',len(new),'overall. 12 km blocks',len(extra),len(corrections),len(keys))
if __name__=='__main__':main()
