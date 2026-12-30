"""Read supplementary engineering attributes from the local Geofabrik extracts.

Only selected OSM tags are retained. These resolve the difference between
mapped pole positions and ordinary shape vertices, capacity-related
dimensions, and freestanding, rooftop and other types of tower.
"""
import json
import os
from pathlib import Path
import osmium
from survey import HERE, read_survey

CACHE = Path(os.environ.get("XC_CACHE", Path(__file__).resolve().parent.parent / "cache"))
TAGS=("power","height","location","tower:type","tower:construction","mast:type",
      "material","generator:output:electricity","generator:type","rotor:diameter",
      "height:hub","generator:height","generator:diameter","voltage","circuits","cables",
      "construction","disused","demolished","razed","abandoned")


def attributes():
    nodes,ways=read_survey()
    keepNodes={i for i,k,x,y,h in nodes}
    keepWays={i for i,k,p in ways}
    sources=json.loads((HERE/'sources.json').read_text())
    catalog={}
    line={}
    poles={}
    for src in sources['osm']:
        path=CACHE/'vector'/(src[4:]+'.osm.pbf')
        filt=osmium.filter.TagFilter(*[('power',v) for v in ('pole','tower','line','minor_line')],
                                      *[('man_made',v) for v in ('mast','tower','water_tower','chimney')],
                                      ('generator:source','wind'))
        for feature in osmium.FileProcessor(path).with_filter(filt):
            i=feature.id
            t=feature.tags
            if feature.is_node() and t.get('power')=='pole':
                loc=feature.location
                if loc.valid():poles[i]=[loc.lon,loc.lat,t.get('height','')]
            elif feature.is_node() and i in keepNodes:
                catalog[i]={k:v for k in TAGS if (v:=t.get(k))}
            elif feature.is_way() and i in keepWays:
                line[i]={k:v for k in TAGS if (v:=t.get(k))}
        print(src,len(catalog),len(line),len(poles),flush=True)
    out=HERE/'attributes.json'
    tmp=out.with_suffix('.tmp')
    tmp.write_text(json.dumps(dict(catalog=catalog,line=line,poles=list(poles.values())),separators=(',',':')))
    tmp.replace(out)


if __name__=='__main__':attributes()
