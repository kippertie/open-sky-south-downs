"""Build the curated defence-fabric cache from the local town catalogue."""
from pathlib import Path
import json, os, sqlite3, sys

HERE = Path(__file__).resolve()
ATLAS = HERE.parents[2]
if str(ATLAS) not in sys.path: sys.path.insert(0, str(ATLAS))
from towns.catalogue import connect as town_connect, get, descendants

SITES = {
    "r3851561": "Hurst Castle", "w37621913": "Carisbrooke Castle",
    "w108538775": "Yarmouth Castle", "w29846121": "Portchester Castle",
    "w10524564": "Calshot Castle", "r16431": "Southsea Castle",
    "w22927416": "Fort Nelson", "w147476398": "Portland Castle",
    "w239055486": "Fort Brockhurst", "w1062179688": "Fort Grange",
    "w305692493": "Fort Gomer", "w7824020": "Fort Purbrook",
    "w22927464": "Fort Widley", "w1062178441": "Fort Gilkicker",
    "w305735003": "Fort Monckton", "w1062175191": "Fort Cumberland",
    "w52467063": "Conwy Castle", "w70264991": "Caernarfon Castle",
    "w117407449": "Harlech Castle", "w138704315": "Castell y Bere",
    "r1721074": "Raglan Castle", "w350627267": "Chepstow Castle",
    "r14064570": "Conwy Town Walls", "r14064571": "Caernarfon Town Walls",
    "w29329595": "Chepstow Port Wall", "w29333580": "Chepstow Portwall",
}

def klass(f):
    k, tags = f.kind, f.tags
    if k in ("wall", "defensive_wall") or tags.get("barrier") == "wall": return "wall"
    if k in ("castle_keep", "tower"): return "tower"
    if k in ("castle_gate",) or "gate" in (f.name or "").lower(): return "gatehouse"
    if k == "ruin": return "ruin"
    if k in ("fort", "castle", "ruined_castle"): return "main_structure"
    if k == "building_part": return "building_part"
    if k == "building": return "building"
    return k

def main():
    cache = Path(os.environ.get("XC_CACHE", ATLAS.parent / "cache"))
    src = cache / "towns" / "towns.sqlite3"
    outdir = cache / "defences"; outdir.mkdir(parents=True, exist_ok=True)
    out = outdir / "defences.sqlite3"
    if out.exists(): out.unlink()
    srcdb = town_connect(src)
    db = sqlite3.connect(out)
    db.executescript("""
      PRAGMA page_size=4096; PRAGMA journal_mode=DELETE; PRAGMA synchronous=FULL;
      PRAGMA application_id=1145391174; PRAGMA user_version=1;
      CREATE TABLE sites(uid TEXT PRIMARY KEY,name TEXT NOT NULL,kind TEXT NOT NULL,
        geometry_role TEXT NOT NULL,easting REAL,northing REAL,area_m2 REAL,condition TEXT,
        tags TEXT NOT NULL,source_uid TEXT NOT NULL,site_geometry_included INTEGER NOT NULL DEFAULT 0);
      CREATE TABLE element(id INTEGER PRIMARY KEY,uid TEXT NOT NULL,site_uid TEXT NOT NULL,
        name TEXT,kind TEXT NOT NULL,role TEXT NOT NULL,geometry_role TEXT NOT NULL,
        structural_class TEXT NOT NULL,condition TEXT,height_m REAL,width_m REAL,source TEXT NOT NULL,
        alternate INTEGER NOT NULL DEFAULT 0,tags TEXT NOT NULL,geom BLOB NOT NULL,
        UNIQUE(site_uid,uid,alternate));
      CREATE VIRTUAL TABLE element_index USING rtree(id,min_e,max_e,min_n,max_n);
      CREATE INDEX element_site ON element(site_uid);
      CREATE INDEX element_kind ON element(structural_class);
    """)
    for uid, expected in SITES.items():
        root = get(srcdb, uid)
        if not root: raise RuntimeError(f"Missing catalogue root {uid}")
        db.execute("INSERT INTO sites VALUES(?,?,?,?,?,?,?,?,?,?,?)", (
            uid, root.name or expected, root.kind, root.geometry_role, root.easting,
            root.northing, root.area_m2, root.condition, json.dumps(root.tags,sort_keys=True),
            root.source_id, int(root.geometry_role in ("footprint", "alignment"))))
        records = []
        # A footprint-root is a mapped structure. A site/boundary root is never
        # emitted as scenery; only its linked component geometries are eligible.
        if root.geometry_role in ("footprint", "alignment"): records.append(root)
        records.extend(f for f in descendants(srcdb, uid) if f.alias_of is None)
        seen = set()
        for f in records:
            if f.geometry is None or f.geometry.is_empty or f.geometry_role not in ("footprint", "alignment"):
                continue
            # Avoid duplicate relationship paths to the same geometry.
            key = (f.uid, f.geometry.wkb)
            if key in seen: continue
            seen.add(key)
            tags = f.tags
            height = f.mapped_dimensions.get("height_m")
            width = f.mapped_dimensions.get("width_m")
            db.execute("""INSERT INTO element(uid,site_uid,name,kind,role,geometry_role,
                structural_class,condition,height_m,width_m,source,alternate,tags,geom)
                VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)""", (
                f.uid, uid, f.name, f.kind, f.role, f.geometry_role, klass(f), f.condition,
                height, width, "OpenStreetMap/Atlas town catalogue", 0,
                json.dumps(tags,sort_keys=True), f.geometry.wkb))
            rid = db.execute("SELECT last_insert_rowid()").fetchone()[0]
            x0,y0,x1,y1 = f.geometry.bounds
            db.execute("INSERT INTO element_index VALUES(?,?,?,?,?)", (rid,x0,x1,y0,y1))
    db.commit(); db.execute("PRAGMA optimize"); db.close(); srcdb.close()
    print(out)

if __name__ == "__main__": main()
