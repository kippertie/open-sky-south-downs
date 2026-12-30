"""Index licensed ROWMaps authority routes into a compact BNG SQLite cache.

Run after acquire.py. The cache stores geometry only, normalized to BNG metres,
with per-route designation, source code and STR-style RTree bounds. No ROWMaps
base map content is included.
"""
from __future__ import annotations
import argparse, hashlib, json, sqlite3
from pathlib import Path
import pyproj
import numpy as np
import shapely as sh

PROJECT = pyproj.Transformer.from_crs(4326, 27700, always_xy=True)


def parts(g):
    if g is None or g.is_empty:
        return
    if g.geom_type == 'LineString':
        if g.length >= 1.0:
            yield g
    elif g.geom_type in ('MultiLineString', 'GeometryCollection'):
        for p in sh.get_parts(g):
            yield from parts(p)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--cache', type=Path, default=Path(__file__).resolve().parents[2] / 'cache' / 'rights')
    ap.add_argument('--output', type=Path)
    a = ap.parse_args()
    out = a.output or a.cache / 'routes.sqlite'
    (a.cache/'screen_manifest.json').unlink(missing_ok=True)
    tmp = out.with_suffix('.sqlite.part')
    tmp.unlink(missing_ok=True)
    con = sqlite3.connect(tmp)
    con.executescript('''PRAGMA journal_mode=OFF; PRAGMA synchronous=OFF; PRAGMA temp_store=MEMORY;
      CREATE TABLE routes(id INTEGER PRIMARY KEY, authority TEXT NOT NULL, name TEXT NOT NULL,
      designation INTEGER NOT NULL, wkb BLOB NOT NULL, length REAL NOT NULL);
      CREATE VIRTUAL TABLE route_bounds USING rtree(id,minx,maxx,miny,maxy);
      CREATE TABLE sources(authority TEXT, name TEXT, designation INTEGER, attribution TEXT, url TEXT, sha256 TEXT, features INTEGER, bytes INTEGER,
      PRIMARY KEY(authority,designation));''')
    credits=json.loads((a.cache/'source_credits.json').read_text())
    entries=credits.get('sources',[])
    authority_info={item['code']:item for item in json.loads((a.cache/'authority_manifest.json').read_text()).get('authorities',[])}
    credit_lines=['# Rights of way data credits','',
      'ROWMaps authority route data, compiled from the authority files listed below. Route data is licensed under the OGL version stated on each authority folder page; retain the attribution string and source link for each used route. Route alignments are indicative and are not definitive legal mapping.','']
    for src in sorted(entries,key=lambda x:(x['authority'],x['route_type'])):
        authority=authority_info.get(src['authority'],{})
        license_text=authority.get('licence_evidence','Open Government Licence statement on authority page')
        credit_lines.extend([f"## {src['authority_name']} — route class {src['route_type']}",
          f"Licence evidence: {license_text}", f"Source: {src['url']}", f"Attribution: {src['attribution']}", ''])
    credit_lines.extend(['Acquisition status and SHA-256 checksums: `source_credits.json`.'])
    (a.cache/'credits.md').write_text('\n'.join(credit_lines)+'\n')
    seen=set(); count=0; metres=0.0
    for src in credits.get('sources',[]):
        path=Path(src['path'])
        obj=json.loads(path.read_text())
        code=src['authority']; des=int(src['route_type'])
        con.execute('INSERT OR REPLACE INTO sources VALUES(?,?,?,?,?,?,?,?)',
            (code,src['authority_name'],des,src['attribution'],src['url'],src['sha256'],src['features'],src['bytes']))
        for f in obj.get('features',[]):
            try:
                geom=sh.from_geojson(json.dumps(f.get('geometry')), on_invalid='ignore')
                if geom.is_empty: continue
                geom=sh.transform(geom,PROJECT.transform,interleaved=False)
                for line in parts(geom):
                    # Geometry-identical authority boundary duplicates are common.
                    coords=sh.get_coordinates(line.normalize())
                    snapped=np.rint(coords).astype('<i4',copy=False).tobytes()
                    key=hashlib.blake2b(bytes([des])+snapped,digest_size=16).digest()
                    if key in seen: continue
                    seen.add(key)
                    x,y,r,t=line.bounds
                    count+=1; metres+=line.length
                    con.execute('INSERT INTO routes VALUES(?,?,?,?,?,?)',(count,code,src['authority_name'],des,line.wkb,line.length))
                    con.execute('INSERT INTO route_bounds VALUES(?,?,?,?,?)',(count,x,r,y,t))
            except Exception:
                continue
        con.commit()
        print(f"{code}{des}: {count:,} indexed lines",flush=True)
    con.execute('CREATE INDEX route_source ON routes(authority,designation)')
    con.execute('CREATE INDEX route_length ON routes(length)')
    con.commit(); con.close(); tmp.replace(out)
    print(json.dumps({'database':str(out),'lines':count,'length_km':round(metres/1000,1),'bytes':out.stat().st_size}))

if __name__=='__main__': main()
