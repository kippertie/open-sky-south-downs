"""Filter the public OSM county extracts for airfield geometry and surface tags."""
from pathlib import Path
import osmium,sys,json,os,pyproj,numpy as np,shapely as sh
work=Path(__file__).resolve().parents[1]
source=Path(os.environ.get('XC_INPUTS',str(Path(__file__).resolve().parents[1]/'cache')))/'vector'
proj=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
region=sh.union_all([sh.box(x,y,x+12000,y+12000) for x,y in json.loads((work/'extent.json').read_text())])
bounds=region.difference(sh.union_all([sh.box(460000,91800,568000,132000),sh.box(460000,132000,488800,152400)]))
data={}
factory=osmium.geom.WKBFactory()
for f in sorted(source.glob('*.osm.pbf')):
    print(f.stem,flush=True)
    for obj in osmium.FileProcessor(str(f)).with_locations().with_filter(osmium.filter.KeyFilter('aeroway')):
        if obj.is_relation() or obj.tags.get('aeroway') not in ('aerodrome','runway','taxiway','apron','helipad','airstrip','hangar','windsock'):continue
        ident=('n' if obj.is_node() else 'w')+str(obj.id)
        if ident in data:continue
        try:
            wkb=(factory.create_point if obj.is_node() else factory.create_linestring)(obj)
            geom=sh.transform(sh.from_wkb(wkb),proj.transform,interleaved=False)
            if not bounds.intersects(geom.centroid):continue
            if geom.geom_type=='LineString' and geom.is_ring and obj.tags.get('area','yes')!='no':geom=sh.Polygon(geom).buffer(0)
        except Exception:continue
        tags={k:obj.tags[k] for k in ['aeroway','aerodrome','aerodrome:type','aircraft','gliding','sport','surface','width','name','ref','icao','iata','ele','length','lit','markings','designation','access','military','disused','abandoned','building'] if k in obj.tags}
        data[ident]=[tags,sh.to_geojson(geom)]
(work/'airfields/records.json').write_text(json.dumps(data))
print(len(data))
