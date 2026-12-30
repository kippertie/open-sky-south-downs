PRAGMA application_id=1330858843;
PRAGMA user_version=1;
PRAGMA foreign_keys=ON;
PRAGMA journal_mode=OFF;
PRAGMA synchronous=OFF;

CREATE TABLE metadata (
    key TEXT PRIMARY KEY,
    value TEXT NOT NULL
) WITHOUT ROWID;

CREATE TABLE source (
    id INTEGER PRIMARY KEY,
    identifier TEXT NOT NULL UNIQUE,
    family TEXT NOT NULL,
    licence TEXT NOT NULL,
    provenance TEXT NOT NULL
);

CREATE TABLE feature (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    kind TEXT NOT NULL,
    geometry_role TEXT NOT NULL CHECK(geometry_role IN ('point','axis','area')),
    status TEXT NOT NULL CHECK(status IN ('mapped','restricted','inactive')),
    source_id INTEGER NOT NULL REFERENCES source(id),
    geometry BLOB NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    axis_rad REAL CHECK(axis_rad>=0.0 AND axis_rad<=3.141593),
    geometry_length_m REAL,
    geometry_width_m REAL,
    mapped_length_m REAL,
    mapped_width_m REAL,
    vessel_limit_m REAL,
    mooring_class TEXT,
    craft_class TEXT,
    surface TEXT,
    material TEXT,
    floating INTEGER CHECK(floating IN (0,1)),
    water_kind TEXT,
    wet_fraction REAL,
    foreshore_fraction REAL,
    near_water_m REAL,
    context_id INTEGER REFERENCES feature(id),
    alias_of INTEGER REFERENCES feature(id),
    legacy_scene TEXT,
    priority INTEGER NOT NULL CHECK(priority BETWEEN 0 AND 4)
);
CREATE VIRTUAL TABLE feature_bbox USING rtree_i32(id, min_e, max_e, min_n, max_n);
CREATE INDEX feature_kind ON feature(kind);
CREATE INDEX feature_context ON feature(context_id) WHERE context_id IS NOT NULL;

CREATE TABLE candidate (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    feature_id INTEGER NOT NULL REFERENCES feature(id),
    context_id INTEGER REFERENCES feature(id),
    water_source_id INTEGER NOT NULL REFERENCES source(id),
    method TEXT NOT NULL,
    craft_class TEXT NOT NULL,
    mooring_class TEXT,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    heading_rad REAL NOT NULL CHECK(heading_rad>=0.0 AND heading_rad<=6.283186),
    heading_evidence TEXT NOT NULL,
    length_m REAL NOT NULL CHECK(length_m>0.),
    beam_m REAL NOT NULL CHECK(beam_m>0.),
    water_kind TEXT NOT NULL CHECK(water_kind IN ('tidal_water','inland_surface_water')),
    water_clearance_m REAL NOT NULL,
    foreshore_clearance_m REAL,
    confidence REAL NOT NULL CHECK(confidence>=0. AND confidence<=1.),
    priority INTEGER NOT NULL CHECK(priority BETWEEN 1 AND 4),
    geometry BLOB NOT NULL
);
CREATE VIRTUAL TABLE candidate_bbox USING rtree_i32(id, min_e, max_e, min_n, max_n);
CREATE INDEX candidate_feature ON candidate(feature_id);
CREATE INDEX candidate_context ON candidate(context_id) WHERE context_id IS NOT NULL;
