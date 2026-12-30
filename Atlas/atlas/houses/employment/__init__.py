"""Local geographic evidence for non-domestic premises, in BNG metres."""

from __future__ import annotations

import json
import os
import sqlite3
from pathlib import Path

import shapely as sh


DEFAULT_DB = Path(__file__).resolve().parents[3] / "cache/roofs/employment/employment.sqlite3"
DB = Path(os.environ.get("ATLAS_EMPLOYMENT_DB", DEFAULT_DB))


def read(west, south, east, north, *, categories=None, evidence=None):
    """Return records intersecting a BNG rectangle; each has category/evidence/reason/geometry."""
    if east < west or north < south:
        raise ValueError("Expected west <= east and south <= north")
    clauses = ["b.max_e>=?", "b.min_e<=?", "b.max_n>=?", "b.min_n<=?"]
    args = [west, east, south, north]
    if categories is not None:
        values = [categories] if isinstance(categories, str) else list(categories)
        if not values:
            return []
        clauses.append("f.category IN (" + ",".join("?" for _ in values) + ")")
        args.extend(values)
    if evidence is not None:
        values = [evidence] if isinstance(evidence, str) else list(evidence)
        if not values:
            return []
        clauses.append("f.evidence IN (" + ",".join("?" for _ in values) + ")")
        args.extend(values)
    query = "SELECT f.category,f.evidence,f.reason,f.geometry FROM bounds b JOIN feature f ON f.id=b.id WHERE " + " AND ".join(clauses) + " ORDER BY f.category,f.evidence,f.reason,f.id"
    uri = DB.resolve().as_uri() + "?mode=ro&immutable=1"
    with sqlite3.connect(uri, uri=True) as db:
        return [{"category": c, "evidence": e, "reason": r, "geometry": sh.from_wkb(g)}
                for c, e, r, g in db.execute(query, args)]


def report():
    """Grouped totals from the index metadata."""
    with sqlite3.connect(DB.resolve().as_uri() + "?mode=ro&immutable=1", uri=True) as db:
        values = dict(db.execute("SELECT key,value FROM metadata"))
    return json.loads(values["counts"])
