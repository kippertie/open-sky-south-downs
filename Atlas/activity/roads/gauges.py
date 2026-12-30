"""Survey OSM narrow-gauge track widths and rack sections.
Uses the identical area extracts and way keys as the parent movement survey.
"""
from concurrent.futures import ProcessPoolExecutor
from collections import Counter
from pathlib import Path
import re,osmium as o,numpy as np
from routes import base,C

def read(p):
    out={}
    for w in o.FileProcessor(p,o.osm.WAY).with_filter(o.filter.TagFilter(('railway','narrow_gauge'))):
        tag=w.tags
        gauge=tag.get('gauge','')
        found=re.match(r'^\s*([0-9]{3,4})\b',gauge)
        size=int(found[1]) if found else 0
        rack=tag.get('rack','') or tag.get('railway:rack','')
        out[w.id]=(size,int(bool(rack) and rack.lower()!='no'))
    return out

def extract():
    s=np.load(C/'sites.npy',mmap_mode='r')
    p=np.load(C/'match.npy',mmap_mode='r')
    idx=(s['kind']==16)&(p['tag']==35)
    wanted=np.unique(p['way'][idx])
    ways={}
    with ProcessPoolExecutor(max_workers=3)as pool:
        for result in pool.map(read,sorted((base/'cache/vector').glob('*.osm.pbf'))):
            ways.update(result)
    assert all(w in ways for w in wanted)
    out=np.array([[w,*ways[w]]for w in wanted],dtype='<i8')
    np.save(C/'gauges.npy',out)
    print(len(wanted),'ways',Counter(ways[w]for w in wanted))
if __name__=='__main__':extract()
