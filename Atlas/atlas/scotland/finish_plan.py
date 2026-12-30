"""Final narrow selection of native Scottish surveys, guided by in-force sightlines."""
import json
from ..terrain import full,write,stamp,intersects,name,scot_key
from ..revision import ROOT,NEW,SRC
def make(limit=23.8e9):
    rows=json.loads((NEW/'metrics/remaining-scotland.json').read_bytes())
    # Among the remaining records favour gaps by clubs, mapped flight km
    # and the broad high-gain tiles selected in the visibility review.
    def rank(v):
        merit=v['km']+22*v['near']+.185*v['km2']*(1 if v['budget']<=95 else .59)
        return merit/((1+v['bytes']/1e7)**.94)
    folder=SRC/'scotland/final'
    original=SRC/'scotland'
    source=json.loads((NEW/'scotland/footprints.json').read_bytes())
    native={r['key']for r in source if r['metre']<1.01}
    available={r['key']:r for r in source if r['metre']>1.01}
    chosen=[];bounds=[];keys=[];size=0
    for candidate in sorted(rows,key=rank,reverse=True):
        a,b=candidate['ground'],candidate['surface']
        if a in native or b in native or a not in available or b not in available:continue
        if size+candidate['bytes']>limit:continue
        x,y=available[a],available[b]
        assert scot_key(x)==scot_key(y)
        assert x['source_bytes']+y['source_bytes']==candidate['bytes']
        assert x['native_metre']<=1.001 and y['native_metre']<=1.001
        size+=candidate['bytes'];keys.extend([a,b]);chosen.append(candidate)
        bounds.extend([x['bounds'],y['bounds']])
    assert len(keys)==len(set(keys)) and native.isdisjoint(keys)
    touched=sorted(name(x,y) for x,y in full if any(intersects((x-500,y-500,x+12500,y+12500),b) for b in bounds))
    stamp('selected',len(chosen),'pairs',size,'bytes',len(touched),'blocks',*[round(sum(x[k]for x in chosen),2)for k in ['km','near','km2']])
    folder.mkdir()
    write(folder/'inventory.csv',(original/'inventory.csv').read_bytes())
    write(folder/'paired.txt',('\n'.join(keys)+'\n').encode())
    write(NEW/'metrics/revision/future-scotland.txt',('\n'.join(touched)+'\n').encode())
if __name__=='__main__':make()
