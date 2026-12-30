"""Anonymous spatial index of explicitly mapped agricultural places and structures."""
from __future__ import annotations
import os, sqlite3, json
from pathlib import Path
import shapely as sh
_DEFAULT=Path(__file__).resolve().parents[3]/'cache'/'roofs'/'agriculture'/'agriculture.sqlite3'
KINDS=('farmyard','farmland','building','installation','vineyard')
def read(west,south,east,north, *, kinds=None, path=None):
    """Return intersecting features as full Shapely geometry in EPSG:27700 metres."""
    bounds=tuple(map(float,(west,south,east,north)))
    if bounds[0]>=bounds[2] or bounds[1]>=bounds[3]: raise ValueError('expected nonempty BNG bounds')
    selected=set(KINDS if kinds is None else ([kinds] if isinstance(kinds,str) else kinds))
    if not selected<=set(KINDS): raise ValueError(f'kinds must be selected from {KINDS}')
    if not selected:return []
    dbpath=Path(path or os.environ.get('ATLAS_AGRICULTURE_DB',_DEFAULT)).resolve(strict=True)
    with sqlite3.connect(dbpath.as_uri()+'?mode=ro&immutable=1',uri=True) as db:
        marks=','.join('?' for _ in selected)
        rows=db.execute(f'''SELECT f.kind,f.subtype,f.geometry,f.attributes FROM bounds b JOIN feature f USING(id)
          WHERE b.min_e<=? AND b.max_e>=? AND b.min_n<=? AND b.max_n>=? AND f.kind IN ({marks})
          ORDER BY f.kind,f.subtype,f.min_n,f.min_e''',(bounds[2],bounds[0],bounds[3],bounds[1],*sorted(selected))).fetchall()
    return [{'kind':k,'subtype':s,'geometry':sh.from_wkb(g),'attributes':json.loads(a)} for k,s,g,a in rows]
