"""Coastal and tidal polygons, clipped outside the normal 160-metre block gutter."""
from pathlib import Path
import zlib,struct,sys,json
import shapely as sh,numpy as np,pyogrio.raw as ogr
work=Path(__file__).resolve().parents[1];source=Path(sys.argv[1])
pairs=json.loads((work/'atlas/bake.json').read_text())
out=work/'layers/tidal.new'
out.mkdir(exist_ok=True)
for k,name in [(78,'TidalWater'),(79,'Foreshore')]:
    features=[]
    for p in sorted(source.glob('*_'+name+'.shp')):
        g=sh.from_wkb(ogr.read(p,columns=[])[2])
        g[~sh.is_valid(g)]=sh.buffer(g[~sh.is_valid(g)],0)
        features.extend(g)
    tree=sh.STRtree(features)
    print(name,'source polygons',len(features),flush=True)
    for x,y in pairs:
        region=sh.box(x-220,y-220,x+12220,y+12220)
        ids=np.sort(tree.query(region,predicate='intersects'))
        if not len(ids):continue
        pack=bytearray()
        for i,g in zip(ids,sh.intersection(tree.geometries[ids],region)):
            if not g.area:continue
            w=g.wkb
            pack.extend(struct.pack('<qBBfI',i,k,0,0.,len(w)));pack.extend(w)
        if pack:
            data=zlib.compress(pack,4)
            with (out/f'{x}_{y}.z').open('ab') as f:
                f.write(struct.pack('<I',len(data)));f.write(data)
print(len(list(out.glob('*.z'))),'blocks',flush=True)
out.rename(work/'layers/tidal')
