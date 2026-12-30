PRAGMA application_id=1330858840;
PRAGMA user_version=1;
PRAGMA foreign_keys=ON;
CREATE TABLE metadata (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE source (
    uid TEXT PRIMARY KEY,
    family TEXT NOT NULL,
    provenance TEXT NOT NULL
) WITHOUT ROWID;
CREATE TABLE site (
    code INTEGER PRIMARY KEY,
    label TEXT NOT NULL,
    directory_e REAL NOT NULL,
    directory_n REAL NOT NULL,
    matched_osm TEXT,
    matched_label TEXT,
    match_status TEXT NOT NULL,
    note TEXT
);
CREATE TABLE site_documentation (
    site_code INTEGER PRIMARY KEY REFERENCES site(code),
    source_uid TEXT NOT NULL REFERENCES source(uid)
) WITHOUT ROWID;
CREATE TABLE location (
    id INTEGER PRIMARY KEY,
    site_code INTEGER NOT NULL REFERENCES site(code),
    label TEXT NOT NULL,
    source_uid TEXT,
    evidence TEXT NOT NULL,
    geom BLOB,
    geometry_role TEXT NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    search BLOB NOT NULL
);
CREATE INDEX location_site ON location(site_code);
CREATE VIRTUAL TABLE location_bounds USING rtree(id,min_e,max_e,min_n,max_n);
CREATE TABLE feature (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    family TEXT NOT NULL,
    source_uid TEXT NOT NULL REFERENCES source(uid),
    role TEXT NOT NULL,
    geometry_role TEXT NOT NULL,
    geom BLOB NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    name TEXT,
    state TEXT,
    surface TEXT,
    part_angle_rad REAL,
    major_m REAL,
    minor_m REAL,
    area_m2 REAL,
    measured_length_m REAL,
    tagged_width_m REAL,
    dimension_evidence TEXT NOT NULL,
    tags TEXT NOT NULL
);
CREATE TABLE location_feature (
    location_id INTEGER NOT NULL REFERENCES location(id),
    feature_id INTEGER NOT NULL REFERENCES feature(id),
    role TEXT NOT NULL,
    evidence TEXT NOT NULL,
    confidence REAL NOT NULL,
    PRIMARY KEY(location_id,feature_id)
) WITHOUT ROWID;
CREATE INDEX location_feature_lookup ON location_feature(feature_id);
CREATE TABLE runway_axis (
    location_id INTEGER NOT NULL REFERENCES location(id),
    centreline_id INTEGER NOT NULL REFERENCES feature(id),
    strip_outline_id INTEGER REFERENCES feature(id),
    evidence TEXT NOT NULL,
    coverage REAL,
    width_m REAL,
    width_source TEXT,
    PRIMARY KEY(location_id,centreline_id)
) WITHOUT ROWID;
CREATE TABLE os_match (
    feature_id INTEGER NOT NULL REFERENCES feature(id),
    os_feature_id INTEGER NOT NULL REFERENCES feature(id),
    overlap_of_osm REAL NOT NULL,
    overlap_of_os REAL NOT NULL,
    PRIMARY KEY(feature_id,os_feature_id)
) WITHOUT ROWID;
