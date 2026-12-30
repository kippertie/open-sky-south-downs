"""Anonymous offline catalogue of mapped farm silage, grain silos and tanks."""
from __future__ import annotations

import json
import hashlib
import os
from pathlib import Path

import shapely as sh

_DEFAULT = Path(__file__).resolve().parents[3] / "cache" / "monuments" / "silage_sites" / "candidates.json"
_OBSERVATIONS = _DEFAULT.with_name("observations.json")


def iter_candidates(path=None):
    """Yield eligible records from the offline catalogue.

    Records contain ``category``, full Shapely ``geometry`` in EPSG:27700,
    optional mapped ``dimensions_m`` and attested ``height_m``, and aggregate
    ``conflict_notes``. Source IDs, names and tags are not exposed.
    """
    source = Path(path or os.environ.get("ATLAS_SILAGE_CATALOGUE", _DEFAULT))
    data = json.loads(source.read_text())
    if data.get("crs") != "EPSG:27700" or data.get("version") != 1:
        raise ValueError("Unsupported silage catalogue")
    for row in data["candidates"]:
        item = dict(row)
        item["geometry"] = sh.from_wkb(bytes.fromhex(item.pop("geometry_wkb")))
        item["candidate_id"] = hashlib.sha256(
            item["category"].encode("ascii") + b"\0" + sh.to_wkb(item["geometry"])
        ).hexdigest()[:24]
        yield item


def iter_observations(path=None):
    """Yield anonymous terrain, paired surface, road and wall observations."""
    source = Path(path or os.environ.get("ATLAS_SILAGE_OBSERVATIONS", _OBSERVATIONS))
    data = json.loads(source.read_text())
    if data.get("version") != 1:
        raise ValueError("Unsupported silage observation catalogue")
    yield from data["records"]


__all__ = ["iter_candidates", "iter_observations"]
