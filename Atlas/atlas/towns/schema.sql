PRAGMA application_id = 1330858835;
PRAGMA user_version = 1;
PRAGMA foreign_keys = ON;

CREATE TABLE metadata (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE source (
    id TEXT PRIMARY KEY,
    family TEXT NOT NULL,
    provenance TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE feature (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    source_id TEXT NOT NULL REFERENCES source(id),
    country TEXT,
    name TEXT,
    kind TEXT NOT NULL,
    role TEXT NOT NULL CHECK (role IN ('landmark','site','cue','component','settlement')),
    priority INTEGER NOT NULL CHECK (priority BETWEEN 1 AND 4),
    geometry_role TEXT NOT NULL CHECK (geometry_role IN ('footprint','boundary','alignment','location','members')),
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    geom BLOB NOT NULL,
    angle_rad REAL,
    major_m REAL,
    minor_m REAL,
    area_m2 REAL,
    rectangle_fill REAL,
    circularity REAL,
    condition TEXT,
    height_m REAL,
    min_height_m REAL,
    roof_height_m REAL,
    eaves_m REAL,
    levels REAL,
    min_level REAL,
    roof_levels REAL,
    width_m REAL,
    diameter_m REAL,
    roof_direction_grid REAL,
    tags TEXT NOT NULL,
    duplicate_of INTEGER REFERENCES feature(id),
    attached INTEGER NOT NULL DEFAULT 0 CHECK (attached IN (0,1))
);
CREATE VIRTUAL TABLE feature_bbox USING rtree(id,min_e,max_e,min_n,max_n);
CREATE INDEX feature_name ON feature(name COLLATE NOCASE);
CREATE INDEX feature_class ON feature(country,kind,role);
CREATE INDEX feature_aliases ON feature(duplicate_of) WHERE duplicate_of IS NOT NULL;

CREATE TABLE link (
    parent INTEGER NOT NULL REFERENCES feature(id),
    child INTEGER NOT NULL REFERENCES feature(id),
    reason TEXT NOT NULL,
    score REAL NOT NULL,
    PRIMARY KEY(parent, child, reason),
    CHECK(parent != child)
) WITHOUT ROWID;
CREATE INDEX link_child ON link(child, parent);

CREATE TABLE os_footprint (
    uid TEXT PRIMARY KEY,
    source_id TEXT NOT NULL REFERENCES source(id),
    geom BLOB NOT NULL,
    featcode INTEGER,
    area_m2 REAL NOT NULL
) WITHOUT ROWID;

CREATE TABLE os_match (
    feature_id INTEGER NOT NULL REFERENCES feature(id),
    footprint_uid TEXT NOT NULL REFERENCES os_footprint(uid),
    rank INTEGER NOT NULL,
    method TEXT NOT NULL CHECK(method IN ('overlap','contains','near')),
    confidence REAL NOT NULL CHECK(confidence BETWEEN 0 AND 1),
    feature_cover REAL,
    os_cover REAL,
    distance_m REAL,
    usable_fallback INTEGER NOT NULL CHECK(usable_fallback IN (0,1)),
    PRIMARY KEY(feature_id, footprint_uid),
    UNIQUE(feature_id, rank)
) WITHOUT ROWID;

CREATE TABLE previous_architecture (
    feature_id INTEGER NOT NULL REFERENCES feature(id),
    placement INTEGER NOT NULL,
    role TEXT NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    angle_rad REAL NOT NULL,
    length_m REAL NOT NULL,
    width_m REAL NOT NULL,
    eaves_m REAL NOT NULL,
    top_m REAL NOT NULL,
    flags INTEGER NOT NULL,
    source TEXT NOT NULL,
    PRIMARY KEY(feature_id, placement)
) WITHOUT ROWID;
