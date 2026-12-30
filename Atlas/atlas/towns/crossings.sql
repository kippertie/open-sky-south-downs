PRAGMA application_id=1330858837;
PRAGMA user_version=1;
PRAGMA foreign_keys=ON;
CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE source (id TEXT PRIMARY KEY, provenance TEXT NOT NULL) WITHOUT ROWID;
CREATE TABLE bridge (
    id INTEGER PRIMARY KEY,
    uid TEXT NOT NULL UNIQUE,
    name TEXT,
    priority INTEGER NOT NULL CHECK(priority BETWEEN 2 AND 4),
    design TEXT NOT NULL,
    design_source TEXT NOT NULL,
    material TEXT,
    modes TEXT NOT NULL,
    length_m REAL NOT NULL,
    width_m REAL NOT NULL,
    width_source TEXT NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    main_axis BLOB NOT NULL,
    outline BLOB,
    os_water TEXT NOT NULL,
    tags TEXT NOT NULL
);
CREATE VIRTUAL TABLE bounds USING rtree(id,min_e,max_e,min_n,max_n);
CREATE INDEX bridge_name ON bridge(name COLLATE NOCASE);
CREATE TABLE axis (
    bridge_id INTEGER NOT NULL REFERENCES bridge(id),
    axis INTEGER NOT NULL,
    mode TEXT NOT NULL,
    length_m REAL NOT NULL,
    width_m REAL NOT NULL,
    width_source TEXT NOT NULL,
    geom BLOB NOT NULL,
    way_ids TEXT NOT NULL,
    PRIMARY KEY(bridge_id,axis)
) WITHOUT ROWID;
CREATE TABLE part (
    bridge_id INTEGER NOT NULL REFERENCES bridge(id),
    uid TEXT NOT NULL,
    role TEXT NOT NULL,
    source_id TEXT NOT NULL REFERENCES source(id),
    transport TEXT,
    layer INTEGER,
    geom BLOB NOT NULL,
    tags TEXT NOT NULL,
    endpoint_nodes TEXT NOT NULL,
    PRIMARY KEY(bridge_id,uid)
) WITHOUT ROWID;
CREATE INDEX part_uid ON part(uid);
CREATE TABLE support (
    bridge_id INTEGER NOT NULL REFERENCES bridge(id),
    uid TEXT NOT NULL,
    kind TEXT NOT NULL,
    source_id TEXT NOT NULL REFERENCES source(id),
    station_m REAL NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    tagged_height_m REAL,
    evidence TEXT NOT NULL,
    confidence REAL NOT NULL,
    geom BLOB NOT NULL,
    tags TEXT NOT NULL,
    PRIMARY KEY(bridge_id,uid)
) WITHOUT ROWID;
CREATE TABLE layout_hint (
    bridge_id INTEGER NOT NULL REFERENCES bridge(id),
    ordinal INTEGER NOT NULL,
    kind TEXT NOT NULL,
    station_m REAL NOT NULL,
    easting REAL NOT NULL,
    northing REAL NOT NULL,
    published_height_m REAL,
    published_height_reference TEXT,
    position_uncertainty_m REAL NOT NULL,
    evidence TEXT NOT NULL,
    PRIMARY KEY(bridge_id,ordinal)
) WITHOUT ROWID;
CREATE TABLE os_axis_part (
    bridge_id INTEGER NOT NULL,
    axis INTEGER NOT NULL,
    os_uid TEXT NOT NULL,
    source_layer TEXT NOT NULL,
    geom BLOB NOT NULL,
    matched_length_m REAL NOT NULL,
    cross_track_m REAL NOT NULL,
    tags TEXT NOT NULL,
    PRIMARY KEY(bridge_id,axis,os_uid),
    FOREIGN KEY(bridge_id,axis) REFERENCES axis(bridge_id,axis)
) WITHOUT ROWID;
