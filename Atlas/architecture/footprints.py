"""Join selected OpenStreetMap places of worship to OS OpenMap Local building coverage."""
from pathlib import Path
from collections import defaultdict
import argparse,json,zlib,struct
import shapely as sh
import numpy as np

REAL={'church','cathedral','chapel','religious','bell_tower','church_tower','spire','minster','abbey'}
TOWERS={'bell_tower','church','church_tower','belfry','spire','steeple','campanile'}
DEFENSIVE={'defensive'}
def classifications(t):
    if t.get('building') in {'demolished','no','ruins','construction','house','garage','apartments','residential','commercial','office'}:return
    if t.get('tower:type') in TOWERS or t.get('building:part') in ('bell_tower','spire','church_tower'):return 'tower'
    if t.get('tower:type') in ('cooling','cooling_tower') or t.get('man_made')=='cooling_tower':
        if t.get('man_made') or t.get('building'):return 'cooling'
        return
    if t.get('tower:type') in DEFENSIVE:return 'defence'
    if t.get('wikidata')=='Q1602700' and t.get('name')=='Radcliffe Camera':return 'reviewed'
    if t.get('wikidata') in {'Q941276','Q208234','Q208181','Q26300583'} and t.get('building'):return 'reviewed'
    if (t.get('building') in REAL or t.get('amenity')=='place_of_worship' and t.get('religion')=='christian'):
        return 'church'

def block(p,step=12000):return (460000+int((p.x-460000)//step)*step,91800+int((p.y-91800)//step)*step)
def buildings(directory,e,n):
    raw=[]
    for src in sorted(directory.glob(f'os_*/{e}_{n}.z')):
        if src.parent.name.endswith('.new'):continue
        with src.open('rb') as f:
            while size:=f.read(4):
                slab=zlib.decompress(f.read(struct.unpack('<I',size)[0]));pos=0
                while pos<len(slab):
                    ident,k,flags,w,num=struct.unpack_from('<qBBfI',slab,pos);pos+=18
                    if k==71:raw.append(slab[pos:pos+num])
                    pos+=num
    g=sh.from_wkb(raw)
    bad=~sh.is_valid(g)
    if bad.any():g[bad]=sh.buffer(g[bad],0)
    return g[sh.area(g)>24.]

def catalogue(folder):
    unique={}
    for f in sorted(folder.glob('*.json')):
        for uid,t,wkt in json.loads(f.read_text()):
            if uid in unique:continue
            kind=classifications(t)
            if not kind:continue
            shape=sh.from_wkt(wkt)
            if shape.is_empty:continue
            if kind=='cooling':
                if shape.area<800 or 4*np.pi*shape.area/(shape.length**2)<.92:continue
            elif shape.area and (shape.area>15500. or shape.area<(85 if kind=='church' else 12)):continue
            unique[uid]=kind,t,shape
    return unique

def join(folder,layers,dest):
    mapping=defaultdict(list)
    for uid,(kind,t,g) in catalogue(folder).items():mapping[block(g.centroid)].append((uid,kind,t,g))
    out={}
    for num,((x,y),group) in enumerate(sorted(mapping.items())):
        polygons=buildings(layers,x,y)
        idx=sh.STRtree(polygons)
        for uid,kind,t,g in group:
            ids=idx.query(g,predicate='intersects')
            footprint=None;overlap=0.
            if len(ids):
                pieces=polygons[ids]
                if g.area:
                    area=sh.area(sh.intersection(pieces,g))
                    j=int(np.argmax(area))
                    footprint=pieces[j]
                    overlap=min(1.,float(area.sum()/g.area))
                else:
                    footprint=pieces[np.argmin(sh.area(pieces))]
                    overlap=1.
            if kind=='church' and (footprint is None or overlap<.43):continue
            if not g.area:
                if kind in ('tower','defence'):
                    # A node supplies the measured position, not the
                    # footprint. Use a small support window on the EA grid.
                    g=sh.box(g.x-3.3,g.y-3.3,g.x+3.3,g.y+3.3)
                else:
                    if not footprint or footprint.area<72 or footprint.area>3400 or kind!='church':continue
                    g=footprint
            if kind=='church' and not 85<=g.area<=15500:continue
            if footprint is not None and footprint.area>22000:footprint=None
            out[uid]=[kind,t,sh.to_wkt(g,rounding_precision=2),sh.to_wkt(footprint,rounding_precision=2) if footprint else None,round(overlap,3)]
        if num%50==0:print('Joined',num,len(out),flush=True)
    tmp=dest.with_suffix('.part');tmp.write_text(json.dumps(out,ensure_ascii=False,separators=(',',':'))+'\n')
    tmp.replace(dest)
    print('Finished',len(out),'candidates',flush=True)

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('counties','layers','dest'):p.add_argument(k,type=Path)
    a=p.parse_args();join(a.counties,a.layers,a.dest)
