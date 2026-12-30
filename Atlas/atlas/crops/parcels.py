"""Stable per-field CROME labels from the national 20 m crop raster.

``classify(polygons)`` accepts an iterable/1-D array of uncut BNG Shapely
Polygon or MultiPolygon objects. It returns parallel uint8 arrays: class IDs
from :mod:`atlas.crops.rasterize` and confidence scores in [0, 255]. A polygon
is classified from CROME pixel centres inside it, giving pixels at least 20 m
inside the field three times the weight of its border pixels. Thus each field
receives one stable class instead of retaining CROME's hexagonal mosaic.

Exact normalized WKB digests are memoized in a small SQLite cache shared by
the up to three concurrent scenery builders. Identical uncut geometry in
adjacent blocks therefore receives the same result. Set ``CROME_RASTER`` to
override the default local cache path.
"""

from __future__ import annotations

import hashlib
import math
import os
import sqlite3
from pathlib import Path
from typing import Iterable

import numpy as np
import rasterio
import shapely
from rasterio.windows import Window


_CACHE_VERSION = "v1"
_PIXEL_M = 20.0
_CROME_CELL_AREA = 4156.0
_FULL_CONFIDENCE_CELLS = 12.0
_MAX_CACHE_BYTES = 4 * 1024**3
_CACHE_HEADROOM = 64 * 1024**2
_DB: sqlite3.Connection | None = None
_DB_PID: int | None = None


def _raster_path() -> Path:
    explicit = os.environ.get("CROME_RASTER")
    if explicit:
        return Path(explicit).expanduser()
    atlas = Path(__file__).resolve().parents[2]
    return atlas / "cache" / "agriculture" / "Crops.tif"


def _db_path() -> Path:
    explicit = os.environ.get("CROME_CACHE_DB")
    if explicit:
        return Path(explicit).expanduser()
    raster = _raster_path()
    stat = raster.stat()
    fingerprint = f"{stat.st_size:x}-{stat.st_mtime_ns:x}"
    return raster.with_name(f"Crops.parcels.{_CACHE_VERSION}.{fingerprint}.sqlite3")


def _connection() -> sqlite3.Connection:
    global _DB, _DB_PID
    pid = os.getpid()
    if _DB is not None and _DB_PID == pid:
        return _DB
    path = _db_path()
    path.parent.mkdir(parents=True, exist_ok=True)
    db = sqlite3.connect(path, timeout=60.0, isolation_level=None)
    db.execute("PRAGMA busy_timeout=60000")
    db.execute(
        "CREATE TABLE IF NOT EXISTS parcel_class "
        "(digest BLOB PRIMARY KEY, label INTEGER NOT NULL, confidence INTEGER NOT NULL) WITHOUT ROWID"
    )
    _DB, _DB_PID = db, pid
    return db


def _digest(geometry: object) -> bytes:
    # Little-endian 2D WKB is stable for the same source feature across blocks.
    if geometry is None:
        return hashlib.blake2b(b"crome-null-geometry", digest_size=16,
                               person=b"CROME-field-v1").digest()
    wkb = shapely.to_wkb(geometry, output_dimension=2, byte_order=1, include_srid=False)
    return hashlib.blake2b(wkb, digest_size=16, person=b"CROME-field-v1").digest()


def _read_cached(db: sqlite3.Connection, digests: list[bytes]) -> dict[bytes, tuple[int, int]]:
    found: dict[bytes, tuple[int, int]] = {}
    # Keep below the conservative SQLite variable limit used by older builds.
    for start in range(0, len(digests), 500):
        batch = digests[start:start + 500]
        marks = ",".join("?" for _ in batch)
        rows = db.execute(
            f"SELECT digest,label,confidence FROM parcel_class WHERE digest IN ({marks})", batch,
        )
        found.update((bytes(d), (int(label), int(conf))) for d, label, conf in rows)
    return found


def _geometry_class(geometry: object, ds: rasterio.io.DatasetReader) -> tuple[int, int]:
    """Return the weighted majority and confidence for one uncut field."""
    if geometry is None or shapely.is_empty(geometry):
        return 0, 0
    if not bool(shapely.is_valid(geometry)):
        geometry = shapely.make_valid(geometry)
        if shapely.is_empty(geometry):
            return 0, 0

    area = float(shapely.area(geometry))
    if not math.isfinite(area) or area <= 0:
        return 0, 0
    minx, miny, maxx, maxy = shapely.bounds(geometry)
    # Use pixel centres and clip the read window to the national raster.
    col0 = max(0, int(math.floor((minx - ds.transform.c) / _PIXEL_M)))
    col1 = min(ds.width, int(math.ceil((maxx - ds.transform.c) / _PIXEL_M)))
    row0 = max(0, int(math.floor((ds.transform.f - maxy) / _PIXEL_M)))
    row1 = min(ds.height, int(math.ceil((ds.transform.f - miny) / _PIXEL_M)))
    if col0 >= col1 or row0 >= row1:
        return 0, 0

    values = ds.read(1, window=Window(col0, row0, col1 - col0, row1 - row0))
    xs = ds.transform.c + (np.arange(col0, col1, dtype=np.float64) + 0.5) * _PIXEL_M
    ys = ds.transform.f - (np.arange(row0, row1, dtype=np.float64) + 0.5) * _PIXEL_M
    xx, yy = np.meshgrid(xs, ys)
    within = shapely.contains_xy(geometry, xx, yy)
    if not within.any():
        return 0, 0

    # Exclude one scale of edge ambiguity for field interiors. Preserve narrow
    # and small plots by falling back to their un-eroded geometry when erosion
    # leaves no pixel centre.
    margin = min(40.0, max(20.0, 0.025 * math.sqrt(area)))
    inner = shapely.buffer(geometry, -margin)
    if not shapely.is_empty(inner):
        interior = within & shapely.contains_xy(inner, xx, yy)
    else:
        interior = np.zeros(within.shape, dtype=bool)
    if not interior.any():
        interior = within
        effective_area = area
    else:
        effective_area = float(shapely.area(inner))

    selected = values[within]
    interior_flat = interior[within]
    valid = selected > 0
    if not valid.any():
        return 0, 0

    classes = selected[valid].astype(np.intp, copy=False)
    weights = np.where(interior_flat[valid], 3.0, 1.0)
    histogram = np.bincount(classes, weights=weights, minlength=18)
    label = int(np.argmax(histogram))
    valid_weight = float(histogram.sum())
    inside_weight = float(np.where(interior_flat, 3.0, 1.0).sum())
    purity = float(histogram[label] / valid_weight)
    coverage = min(1.0, valid_weight / inside_weight) if inside_weight else 0.0

    # CROME cells are about 4,156 m². Twelve independent cell equivalents
    # reach full size confidence; small/narrow plots stay proportionally low.
    evidence_area = min(effective_area, float(interior.sum() if interior.any() else within.sum()) * 400.0)
    evidence_cells = max(0.0, evidence_area / _CROME_CELL_AREA)
    size_factor = min(1.0, math.sqrt(evidence_cells / _FULL_CONFIDENCE_CELLS))
    confidence = int(np.clip(round(255.0 * purity * coverage * size_factor), 0, 255))
    return label, confidence


def classify(polygons: Iterable[object]) -> tuple[np.ndarray, np.ndarray]:
    """Classify a sequence of uncut BNG fields.

    Parameters
    ----------
    polygons:
        A one-dimensional iterable or array of Shapely Polygon or MultiPolygon
        geometries in EPSG:27700. Input order is preserved.

    Returns
    -------
    labels, confidence:
        Parallel 1-D ``numpy.uint8`` arrays. Label 0 indicates no CROME
        coverage or an unusable geometry. Confidence is 0–255; small plots,
        mixed interiors and incomplete coverage receive lower scores.
    """
    geoms = list(polygons)
    labels = np.zeros(len(geoms), dtype=np.uint8)
    confidence = np.zeros(len(geoms), dtype=np.uint8)
    if not geoms:
        return labels, confidence

    digests = [_digest(g) for g in geoms]
    db = _connection()
    cached = _read_cached(db, list(dict.fromkeys(digests)))
    missing: dict[bytes, object] = {}
    for digest, geometry in zip(digests, geoms):
        if digest not in cached:
            missing.setdefault(digest, geometry)

    if missing:
        raster = _raster_path()
        if not raster.is_file():
            raise FileNotFoundError(f"CROME 20 m raster not found: {raster}")
        results: dict[bytes, tuple[int, int]] = {}
        with rasterio.open(raster) as ds:
            if ds.crs is None or ds.crs.to_epsg() != 27700 or ds.res != (_PIXEL_M, _PIXEL_M):
                raise ValueError(f"Expected a 20 m EPSG:27700 CROME raster, got {ds.crs} {ds.res}")
            for digest, geometry in missing.items():
                results[digest] = _geometry_class(geometry, ds)
        # This is only a reusable speed cache. If it approaches the explicit
        # 4 GiB ceiling, finish this call without adding rows.
        dbfile = _db_path()
        estimate = len(results) * 128 + 8192
        if dbfile.stat().st_size + estimate + _CACHE_HEADROOM < _MAX_CACHE_BYTES:
            db.execute("BEGIN IMMEDIATE")
            try:
                db.executemany(
                    "INSERT OR IGNORE INTO parcel_class(digest,label,confidence) VALUES(?,?,?)",
                    ((digest, label, conf) for digest, (label, conf) in results.items()),
                )
                db.execute("COMMIT")
            except Exception:
                db.execute("ROLLBACK")
                raise
        cached.update(results)

    for i, digest in enumerate(digests):
        label, conf = cached[digest]
        labels[i], confidence[i] = label, conf
    return labels, confidence


__all__ = ["classify"]
