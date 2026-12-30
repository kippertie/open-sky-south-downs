PRAGMA application_id=1380929363;
PRAGMA user_version=1;
PRAGMA temp_store=MEMORY;
PRAGMA cache_size=-32768;

CREATE TABLE metadata (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE source (
    region TEXT PRIMARY KEY,
    filename TEXT NOT NULL,
    timestamp TEXT,
    bytes INTEGER NOT NULL CHECK (bytes>=0),
    extractor_sha256 TEXT NOT NULL,
    raw_counts TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE feature (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL,
    feature_type TEXT NOT NULL CHECK (feature_type IN ('colour','solar')),
    scope TEXT NOT NULL CHECK (scope IN (
        'home','residential_context','civic_commercial','airport_industrial','auxiliary','unclassified'
    )),
    region TEXT NOT NULL REFERENCES source(region),
    role TEXT NOT NULL CHECK (role IN (
        'building','building_part','building_marker','array_outline','array_marker','roof_presence'
    )),
    evidence TEXT NOT NULL CHECK (evidence IN (
        'mapped_building','mapped_rooftop','mapped_building_presence','roof_geometry_match'
    )),
    host_uid TEXT,
    host_region TEXT,
    roof_cover REAL CHECK (roof_cover BETWEEN 0.94 AND 1.0),
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    area_m2 REAL,
    length_m REAL,
    width_m REAL,
    axis_deg REAL CHECK (axis_deg >= 0.0 AND axis_deg < 180.0),
    annotations TEXT NOT NULL,
    geometry BLOB NOT NULL,
    UNIQUE(uid,feature_type)
);

CREATE VIRTUAL TABLE feature_bbox USING rtree(id,min_e,max_e,min_n,max_n);

CREATE TABLE region_coverage (
    region TEXT NOT NULL,
    feature_type TEXT NOT NULL,
    scope TEXT NOT NULL,
    role TEXT NOT NULL,
    evidence TEXT NOT NULL,
    observations INTEGER NOT NULL,
    host_buildings INTEGER NOT NULL,
    PRIMARY KEY(region,feature_type,scope,role,evidence)
) WITHOUT ROWID;
