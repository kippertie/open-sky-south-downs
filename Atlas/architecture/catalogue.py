"""Index churches, spires, bell towers, castles and cooling towers in local Geofabrik extracts.

Record only relevant points and footprints for the selected new blocks.
Node and area identifiers are retained to support duplicate checks and audit.
"""
import argparse,json,sys,math
from pathlib import Path
import osmium,shapely as sh
from pyproj import Transformer

KEYS=('building','building:part','building:material','amenity','religion','denomination','man_made','tower:type',
      'tower:construction','height','roof:shape','roof:height','building:height','min_height','name','historic','castle_type',
      'ruins','abandoned','disused','location','material','roof:material','wikidata','wikipedia','architectural_style',
      'power','industrial','building:levels','roof:levels','church','church:type','spire','tower','building:use','church:spire',
      'building:architecture','church:shape','historic:castle','demolished','religious','construction')
BUILDINGS=('church','cathedral','chapel','religious','monastery','abbey','bell_tower','church_tower','spire','castle','cooling_tower','minster')
TYPES=('church','church_tower','bell_tower','belfry','defensive','clock','spire','cooling','cooling_tower','campanile','steeple')
def filter_tags():
    return osmium.filter.TagFilter(*[(t,v) for t in ('building','building:part','building:use') for v in BUILDINGS],
        *[('tower:type',v) for v in TYPES],('amenity','place_of_worship'),('religion','christian'),
        ('man_made','cooling_tower'),('man_made','tower'),('roof:shape','spire'),('historic','castle'),
        ('historic','church'),('historic','tower'),('industrial','cooling_tower'),
        ('name','Radcliffe Camera'))
T=Transformer.from_crs(4326,27700,always_xy=True)
def records(path,blocks):
    factory=osmium.geom.WKBFactory()
    for item in osmium.FileProcessor(path).with_areas(filter_tags()).with_filter(filter_tags()):
        if not (item.is_node() or item.is_area()):continue
        t={k:v for k in KEYS if (v:=item.tags.get(k))}
        if any(t.get(k) in ('yes','demolished','ruins','construction') for k in ('ruins','abandoned','disused','demolished','building:condition')):continue
        if t.get('religion') not in (None,'christian','church_of_england'):continue
        if t.get('man_made')=='tower' and t.get('tower:type') not in TYPES and not t.get('historic') and not t.get('religion') and t.get('building') not in BUILDINGS:continue
        if item.is_node():
            if not item.location.valid():continue
            g=sh.Point(*T.transform(item.location.lon,item.location.lat))
            ident='n'+str(item.id)
        else:
            try:
                g=sh.transform(sh.from_wkb(factory.create_multipolygon(item)),T.transform,interleaved=False)
                if not g.is_valid:g=g.buffer(0)
                if g.is_empty:continue
            except (ValueError,RuntimeError):continue
            ident=('w' if item.from_way() else 'r')+str(item.orig_id())
            if g.area>5000000:continue
        p=g.centroid;x,y=p.x,p.y
        if (460000+int((x-460000)//12000)*12000,91800+int((y-91800)//12000)*12000) not in blocks:continue
        if 460000<=x<568000 and 91800<=y<152400 and (x<488800 or y<132000):continue
        yield [ident,t,sh.to_wkt(g,rounding_precision=2)]
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('extracts',type=Path)
    p.add_argument('region',type=Path)
    p.add_argument('out',type=Path)
    p.add_argument('--only')
    a=p.parse_args()
    blocks=set(map(tuple,json.loads(a.region.read_text())))
    a.out.mkdir(exist_ok=True,parents=True)
    for f in sorted(a.extracts.glob('*.osm.pbf')):
        county=f.name[:-8]
        if a.only and a.only!=county:continue
        path=a.out/(county+'.json')
        if path.exists():continue
        items=list(records(f,blocks))
        temp=path.with_suffix('.part')
        temp.write_text(json.dumps(items,ensure_ascii=False,separators=(',',':'))+'\n')
        temp.replace(path);print(county,len(items),flush=True)
if __name__=='__main__':main()
