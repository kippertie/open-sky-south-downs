"""Retain physical features on named pier footprints, tagged ways and
nodes only. Keep the mapped rail, road and gangway alignments separate."""
from collections import Counter
from pathlib import Path
from . import PUBLIC
from .. import connect,get_feature
from ..extract import TO_BNG
from ...model import SRC
from ....terrain import write
import numpy as np,json,osmium,shapely as sh
PATH=SRC/'monuments/maritime/on-deck.json'
AREAS='isle-of-wight hampshire west-sussex east-sussex dorset essex norfolk lancashire north-yorkshire wales'.split()
KEYS='attraction roller_coaster tourism shelter_type railway'.split()
KEEP='attraction roller_coaster tourism man_made roof:shape building building:levels height min_height railway gauge highway covered shelter_type surface bridge'.split()
def outlines():
    db=connect()
    shapes={uid:get_feature(db,uid)['geometry']for uid in PUBLIC}
    db.close()
    return shapes
def run():
    shapes=outlines();pads={k:v.buffer(4.5)for k,v in shapes.items()}
    index=sh.STRtree(list(pads.values()));names=list(pads)
    # Coarse geographic bins avoid projecting ordinary ways across England.
    from pyproj import Transformer
    ll=Transformer.from_crs(27700,4326,always_xy=True)
    bins=set()
    for g in shapes.values():
        x,y=ll.transform(g.centroid.x,g.centroid.y)
        for i in range(int(x*50)-3,int(x*50)+4):
            for j in range(int(y*50)-2,int(y*50)+3):bins.add((i,j))
    data={}
    for key in AREAS:
        src=SRC/'vector'/(key+'.osm.pbf')
        if not src.exists():continue
        ways=osmium.FileProcessor(src,thread_pool=osmium.io.ThreadPool(2)).with_locations('flex_mem')
        ways=ways.with_filter(osmium.filter.EntityFilter(osmium.osm.NODE|osmium.osm.WAY))
        ways=ways.with_filter(osmium.filter.KeyFilter(*KEYS,'building','highway','amenity'))
        for o in ways:
            node=o.is_node()
            if node:loc=o.location
            elif len(o.nodes):loc=o.nodes[0].location
            else:continue
            if not loc.valid() or (int(loc.lon*50),int(loc.lat*50))not in bins:continue
            pt=sh.Point(*TO_BNG.transform(loc.lon,loc.lat))
            if not len(index.query(pt,predicate='dwithin',distance=80)):continue
            typ=o.tags.get('highway')
            kind=(o.tags.get('attraction')or ('roller_coaster' if 'roller_coaster'in o.tags else None)
              or ('building' if 'building'in o.tags else None)
              or ('shelter' if o.tags.get('amenity')=='shelter'else None)
              or ('rail' if o.tags.get('railway')in ('rail','light_rail','tram','miniature','narrow_gauge')else None)
              or ('road' if typ in ('unclassified','service','tertiary','residential')else None)
              or ('walk' if typ in ('footway','path','pedestrian','cycleway')else None))
            if not kind:continue
            if node:
                if kind in ('rail','road','walk','building'):continue
                g=pt
            else:
                xy=[(n.lon,n.lat)for n in o.nodes if n.location.valid()]
                if len(xy)<2:continue
                a=np.column_stack(TO_BNG.transform(*np.asarray(xy).T))
                closed=len(xy)>=4 and xy[0]==xy[-1]
                if kind=='building'and not closed:continue
                area=closed and(kind not in ('rail','walk','road','roller_coaster')or o.tags.get('area')=='yes')
                g=sh.make_valid(sh.Polygon(a))if area else sh.LineString(a)
            for j in index.query(g,predicate='intersects'):
                uid=names[j];deck=shapes[uid]
                if uid=='w828500145':continue
                if kind in ('walk','rail','road'):
                    overlap=g.intersection(deck)
                    if overlap.length<3.3:continue
                    cut=g.intersection(pads[uid])
                else:
                    if g.area and deck.intersection(g).area<g.area*.32:continue
                    cut=g
                tags={k:o.tags[k]for k in KEEP if k in o.tags}
                ident=('n'if node else'w')+str(o.id)
                data[(uid,ident)]=dict(deck=uid,uid=ident,kind=kind,geometry=sh.to_wkb(sh.set_precision(cut,.05),hex=True),tags=tags)
        print(key,len(data),flush=True)
    write(PATH,json.dumps([data[k]for k in sorted(data)],separators=(',',':')).encode())
    print(Counter(q['kind']for q in data.values()))
def read():
    data={}
    for r in json.loads(PATH.read_bytes()):
        r['geometry']=sh.from_wkb(r['geometry'])
        data.setdefault(r['deck'],[]).append(r)
    return data
if __name__=='__main__':run()
