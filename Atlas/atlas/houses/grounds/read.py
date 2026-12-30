"""Read mapped domestic garden rectangles in British National Grid metres."""
from __future__ import annotations
import os, sqlite3
from pathlib import Path
import numpy as np
KINDS={1:'driveway',2:'entrance',3:'gate',4:'tree'}
_DEFAULT=Path(__file__).resolve().parents[3]/'cache'/'roofs'/'grounds'/'grounds.sqlite3'
def read(west,south,east,north,db_path=None):
    """Return full oriented rectangle rows intersecting the BNG bbox.

    Result maps class names to float64 arrays with columns
    (easting,northing,angle_deg,length_m,width_m,material_code).
    Returned rectangles are full and are not clipped to the query box.
    """
    path=Path(db_path or os.environ.get('ATLAS_GROUNDS_DB',_DEFAULT)).resolve(strict=True)
    west,south,east,north=map(float,(west,south,east,north))
    if west>=east or south>=north:raise ValueError('expected nonempty west,south,east,north BNG bounds')
    with sqlite3.connect(path.as_uri()+'?mode=ro&immutable=1',uri=True) as db:
        rows=db.execute('''select r.e,r.n,r.angle,r.length,r.width,r.kind,r.material from bounds b join rect r on r.id=b.id where b.min_e<=? and b.max_e>=? and b.min_n<=? and b.max_n>=? order by r.kind,r.n,r.e''',(east,west,north,south)).fetchall()
    groups={name:[] for name in KINDS.values()}
    for e,n,angle,length,width,kind,material in rows:
        if kind in KINDS:groups[KINDS[kind]].append((e/10,n/10,angle/100,length/10,width/10,material))
    return {k:np.asarray(v,dtype='f8').reshape(-1,6) for k,v in groups.items() if v}


def gardens(west,south,east,north):
    """Return intersecting, uncut OSM landuse=garden polygons from atlas.landuse."""
    from atlas.landuse import read as read_landuse
    return read_landuse(west,south,east,north).get('garden',np.empty(0,dtype=object))
