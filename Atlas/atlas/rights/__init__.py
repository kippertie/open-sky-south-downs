"""National public rights-of-way supplement.

`bbox((minx, miny, maxx, maxy))` or `bbox(minx, miny, maxx, maxy)` accepts EPSG:27700 metres and returns a
GeoJSON FeatureCollection of line routes clipped to that rectangle. The output
property schema (`kind`, `style`, `width`, `faint`, `source`) is accepted by
`lowlevel.footways.bake.ExtraWays`.
"""
from __future__ import annotations
import json, os, sqlite3
from pathlib import Path
import shapely as sh


def _db_path():
    explicit=os.environ.get('ATLAS_RIGHTS_DB')
    if explicit: return Path(explicit)
    return Path(__file__).resolve().parents[2] / 'cache' / 'rights' / 'routes.sqlite'


def bbox(bounds, south=None, east=None, north=None):
    """Return ROW paths intersecting BNG `(minx,miny,maxx,maxy)` bounds.

    Results are clipped to the requested rectangle and encoded as compact
    GeoJSON BNG coordinates. Category maps ROWMaps footpath/bridleway/restricted
    byway/byway to Atlas kinds 21/22/22/23 respectively.
    """
    if south is None and east is None and north is None:
        x,y,r,t=map(float,bounds)
    elif south is not None and east is not None and north is not None:
        x,y,r,t=map(float,(bounds,south,east,north))
    else:
        raise TypeError('pass one bounds tuple or four BNG coordinates')
    if not (x<r and y<t): raise ValueError('bounds must be minx,miny,maxx,maxy')
    database=_db_path()
    if not (database.parent/'screen_manifest.json').is_file():
        raise RuntimeError('rights cache screening has not completed')
    con=sqlite3.connect(database.resolve().as_uri()+'?mode=ro',uri=True)
    tables={row[0] for row in con.execute("SELECT name FROM sqlite_master WHERE type='table'")}
    if 'gaps' not in tables:
        con.close()
        raise RuntimeError('rights cache has not been screened yet; run atlas.rights.screen')
    rows=con.execute('''SELECT gaps.authority,gaps.designation,gaps.wkb
      FROM gap_bounds JOIN gaps USING(id)
      WHERE maxx>=? AND minx<=? AND maxy>=? AND miny<=?
      ORDER BY gaps.authority,gaps.designation,gaps.id''',(x,r,y,t)).fetchall()
    con.close()
    clip=sh.box(x,y,r,t); features=[]
    kinds={1:(21,0.94,3),2:(22,1.6,3),3:(22,1.6,3),4:(23,2.6,4)}
    for authority,des,wkb in rows:
        geom=sh.intersection(sh.from_wkb(wkb),clip)
        if geom.is_empty: continue
        kind,width,style=kinds.get(des,(21,.94,3))
        for line in sh.get_parts(geom):
            if line.geom_type!='LineString' or line.length<1: continue
            features.append({'type':'Feature','properties':{'kind':kind,'style':style,'width':width,'faint':True,'source':f'{authority}{des}'},'geometry':json.loads(sh.to_geojson(line,indent=None))})
    return {'type':'FeatureCollection','features':features}
