"""Extract OSM centrelines using the same indexed way reader as the XC scenery bake.
Map features © OpenStreetMap contributors, ODbL 1.0, extracts by Geofabrik.
Run with the work directory as the optional first argument. Scratch data are
flat arrays of BNG metres grouped by movement class. No scenery tiles required.
"""
from collections import Counter
from pathlib import Path
import sys,json
import numpy as np
import shapely as sh
HERE=Path(__file__).resolve().parent
def classify(k,flags):
    # Signals in vector/index.py include explicit -1 direction and animal/bicycle
    # access. OSM cycleway (10) and pedestrian (11) differ from animation indices.
    kind=np.full(len(flags),[0,1,2,3,4,5,6,7,8,9,11,10,12,12,14,0,16,2,3,4][k],int)
    if 9<=k<=14:
        if k==14:kind[(flags&16)!=0]=12
        riders=((flags&8)!=0)&((flags&16)==0)
        bike=((flags&32)!=0)&~riders
        kind[bike]=11
        kind[riders]=14
    return kind
class OSMLayers:
    def __init__(self,base):
        self.paths=[p for p in base.glob('osm_*') if not p.name.endswith('.new')]
    def glob(self,pattern):
        filename=pattern.split('/')[-1]
        for p in self.paths:
            file=p/filename
            if file.is_file():yield file

def extract(root,stage=HERE):
    sys.path.insert(0,str(root/'bake'))
    from maps import read
    osmdir=OSMLayers(root/'layers')
    targets=sorted(json.loads((root/'region.json').read_text()))
    spool=stage/'lines';spool.mkdir(parents=True,exist_ok=True)
    # The 160 m geometry gutters and neighbouring county extracts contain many
    # duplicates. Store each OSM way exactly once, before clipping the footprint.
    src={p.name:len(list(p.glob('*.z'))) for p in osmdir.paths}
    if not src:raise RuntimeError('No OSM index directories found.')
    seen=set();counts=Counter();flags_stats=Counter();files={};no_osm=[];meters=Counter()
    for t,(e,n) in enumerate(targets):
        db,sources=read(osmdir,e,n)
        if not sources:no_osm.append([e,n])
        for k in sorted(db):
            if not (1<=k<=19) or k==15:continue
            g,ident,f,_=db[k]
            keep=((f&2)==0)
            # One way cannot be two feature classes in the input schema.
            fresh=np.fromiter(((int(i) not in seen) for i in ident),dtype=bool,count=len(ident))
            seen.update(ident[fresh].tolist())
            flags_stats['duplicate_ways']+=int((~fresh).sum())
            flags_stats['tunnel_ways']+=int((fresh&~keep).sum())
            valid=keep&fresh
            if not valid.any():continue
            g=g[valid];f=f[valid];rev=(f&128)!=0
            if rev.any():
                g[rev]=sh.reverse(g[rev]);flags_stats['reverse_ways']+=int(rev.sum())
            assert np.all(sh.get_type_id(g)==1)
            kinds=classify(k,f)
            one=((f&1)!=0)&((kinds<=8)|(kinds==11))
            codes=kinds*2+one.astype(int)
            for code in np.unique(codes):
                q=g[codes==code]; kind,direction=divmod(int(code),2)
                # Keep through roads and rail in one global group so a journey
                # crossing a 12 km scenery seam never acquires an artificial end.
                name=f'{kind:02d}_{direction}'
                if name not in files:
                    files[name]=(open(spool/(name+'.xy'),'wb'),open(spool/(name+'.counts'),'wb'))
                a,b=files[name];_,pts,(offsets,)=sh.to_ragged_array(q)
                assert np.isfinite(pts).all()
                a.write(pts[:,:2].astype('<f8',copy=False).tobytes())
                b.write(np.diff(offsets).astype('<u4',copy=False).tobytes())
                counts[name]+=len(q);meters[name]+=float(sh.length(q).sum())
        if (t+1)%40==0:print(t+1,'/',len(targets),'unique ways',len(seen),flush=True)
    for a,b in files.values():a.close();b.close()
    stats=dict(source_files=src,blocks=len(targets),no_indexed_extract=no_osm,ways=counts,metres=meters,details=flags_stats)
    (spool/'inventory.json').write_text(json.dumps(stats,indent=2,sort_keys=True)+'\n')
    print('Way totals',counts,flags_stats,'missing',no_osm,flush=True)
if __name__=='__main__':
    extract(Path(sys.argv[1]).resolve() if len(sys.argv)>1 else HERE.parent,
            Path(sys.argv[2]).resolve() if len(sys.argv)>2 else HERE)
