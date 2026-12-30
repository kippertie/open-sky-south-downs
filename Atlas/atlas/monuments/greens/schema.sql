PRAGMA application_id=1196574030;
PRAGMA user_version=1;
PRAGMA temp_store=MEMORY;
PRAGMA cache_size=-16384;

CREATE TABLE metadata(key TEXT PRIMARY KEY,value TEXT NOT NULL) WITHOUT ROWID;

CREATE TABLE source(
    region TEXT PRIMARY KEY, filename TEXT NOT NULL, snapshot TEXT,
    bytes INTEGER NOT NULL, extractor_sha256 TEXT NOT NULL, raw_counts TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE feature(
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    region TEXT NOT NULL REFERENCES source(region),
    kind TEXT NOT NULL,
    role TEXT NOT NULL CHECK(role IN ('point','line','area')),
    centroid_e REAL NOT NULL,
    centroid_n REAL NOT NULL,
    anchor_e REAL NOT NULL,
    anchor_n REAL NOT NULL,
    area_m2 REAL,
    length_m REAL,
    width_m REAL,
    axis_deg REAL CHECK(axis_deg>=0 AND axis_deg<180),
    geometry_form TEXT CHECK(geometry_form IN ('roundish','rectilinear','irregular','multipart')),
    town_kind TEXT,
    town_geometry_role TEXT,
    area_peer_uid TEXT REFERENCES feature(uid) DEFERRABLE INITIALLY DEFERRED,
    area_peer_basis TEXT CHECK(area_peer_basis IN ('same_kind_contains','square_in_pedestrian_area')),
    attributes TEXT NOT NULL,
    geometry BLOB NOT NULL,
    CHECK((area_peer_uid IS NULL)=(area_peer_basis IS NULL)),
    CHECK((town_kind IS NULL)=(town_geometry_role IS NULL))
);

CREATE VIRTUAL TABLE feature_bbox USING rtree(id,min_e,max_e,min_n,max_n);

CREATE TABLE region_coverage (
    region TEXT NOT NULL,
    kind TEXT NOT NULL,
    role TEXT NOT NULL,
    features INTEGER NOT NULL,
    town_overlaps INTEGER NOT NULL,
    point_area_peers INTEGER NOT NULL,
    landuse_overlaps_expected INTEGER NOT NULL,
    PRIMARY KEY(region,kind,role)
) WITHOUT ROWID;
