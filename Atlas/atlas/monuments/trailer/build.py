"""Build the reviewed glider trailer supplement in the existing Atlas format."""

from __future__ import annotations

import argparse
from collections import Counter
from contextlib import closing
import json
import mmap
import os
from pathlib import Path
import struct
from tempfile import TemporaryDirectory

import numpy as np
import shapely as sh

from ...clubs import club_catalogue as clubs
from ..airfields.build import ORIGINAL
from .scan import configure, sha


def arguments():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cache", type=Path, default=Path(os.environ.get("XC_CACHE", "cache")))
    p.add_argument("--legacy", type=Path, default=Path(os.environ.get("XC_ORIGINAL", ORIGINAL)))
    p.add_argument("--layers", type=Path, default=Path("layers"))
    p.add_argument("--native", action="append", type=Path, help="Native Atlas relief folders by precedence")
    return p.parse_args()


def current_geometry(path, records):
    from ..model import TREE, form, origin, row
    retained = [sh.Polygon(v["clearance_bng"]) for v in records]
    spatial = sh.STRtree(retained)
    seen = set()
    sizes = []
    with path.open("rb") as src, mmap.mmap(src.fileno(), 0, access=mmap.ACCESS_READ) as data:
        _, pages, masks, vertices, stride = struct.unpack_from("<8s4I", data)
        forms_offset = 24 + row.size * pages
        offset = forms_offset + form.size * masks
        for j in range(masks):
            at = forms_offset + j * form.size
            values = data[at:at + form.size]
            if values in seen:
                continue
            seen.add(values)
            east, north, c, s, half_l, half_w, low, high, flag = form.unpack(values)
            assert flag == TREE and low < high
            x, y = east + 502000., north + 108000.
            shape = sh.Polygon([(x + u * c - v * s, y + u * s + v * c) for u, v in (
                (-half_l, -half_w), (half_l, -half_w), (half_l, half_w), (-half_l, half_w))])
            if not any(retained[k].buffer(.02).covers(shape) for k in spatial.query(shape, predicate="intersects")):
                raise ValueError("A vegetation mask extends outside its trailer clearance")
        dtype = np.dtype([("xy", "<i2", (2,)), ("z", "<u2"), ("appearance", "V8")])
        if dtype.itemsize != stride:
            raise ValueError("Unexpected trailer point format")
        for j in range(pages):
            key, start, distant, local, close, _first, _count = row.unpack_from(data, 24 + row.size * j)
            if distant:
                raise ValueError("Trailer geometry belongs to the near or local compartments")
            if not local + close:
                continue
            coords = np.frombuffer(data, dtype=dtype, count=local + close, offset=offset + start * stride)
            east, north = origin(key)
            points = sh.points(coords["xy"][:, 0] * .025 + east, coords["xy"][:, 1] * .025 + north)
            # The audited clearance includes tire and drawbar extents, and
            # more than the 25 mm vertex quantization error.
            inside = spatial.query(points, predicate="within")
            if len(np.unique(inside[0])) != len(points):
                raise ValueError(f"Trailer triangles extend outside accepted parking clearance in page {key}")
            sizes.append((local // 3, close // 3))
            del coords
        if len(seen) != len(records) or sum(a + b for a, b in sizes) * 3 != vertices:
            raise ValueError("Trailer records and index payload have different counts")
    return {"sited_trailers": len(records), "local_triangles": sum(a for a, _ in sizes),
            "close_triangles": sum(b for _, b in sizes), "unique_vegetation_masks": len(seen)}


def compile_addition(opts, dest, root):
    from ..airfields.compile import filter_quantized_triangles
    from ..airfields.ground import Ground
    from ..airfields.selection import Legacy
    from ..model import Model
    from ..region import verify
    from . import mapping, model, plan, review
    from .detect import Body

    clubs_path = opts.cache / "clubs" / "clubs.sqlite3"
    predecessor = opts.cache / "monuments" / "airfields" / "audit.json"
    mapping_path = root / "mapping.json.gz"
    scan_path = root / "scan.json"
    scan = json.loads(scan_path.read_text())
    if any(scan[key] != sha(path) for key, path in (
            ("club_catalogue_sha256", clubs_path), ("airfields_audit_sha256", predecessor),
            ("mapped_context_sha256", mapping_path))):
        raise ValueError("Regenerate the trailer scan for the current club and model evidence")
    previous = plan.stored_props(predecessor)
    mapped = plan.stored_mapping(mapping.read(mapping_path))
    legacy = Legacy(opts.legacy)
    native = tuple(opts.native or (opts.cache.parent / "pack" / "Ridges", opts.cache.parent / "stage" / "Ridges"))
    ground = Ground(native)
    addition = Model()
    placed = []
    notes = []
    unique = []
    source_counts = Counter()
    with closing(clubs.connect(clubs_path)) as db:
        for row in scan["locations"]:
            label = row["club"]
            location_id = row["id"]
            proposed = row.get("candidates", [])
            reviewed = list(review.REVIEWED.get(label, ()))
            exact = row.get("explicit_map", ())
            if not reviewed and not exact:
                if proposed:
                    notes.append({"site": label, "candidate_count": len(proposed), "result": "no reviewed trailer row"})
                continue
            entry = db.execute("SELECT * FROM location WHERE id=?", (location_id,)).fetchone()
            loc = clubs.location_record(entry)
            site, reason = plan.new_site(db, label, loc, legacy, mapped.get(location_id, ()), previous, opts.layers)
            if site is None:
                notes.append({"site": label, "candidate_count": len(proposed), "result": reason})
                continue
            if not reviewed and exact:
                # A new, independently mapped trailer or rigging polygon
                # can qualify a repeatable row before it is added to the
                # reviewed set. Every candidate still needs LiDAR support.
                exact_zone = site.trailer.union(site.rigging)
                if not exact_zone.is_empty:
                    proposed = [raw for raw in proposed if exact_zone.covers(Body(**raw).polygon(.35))]
                    reviewed.append(review.Window(
                        "mapped trailer or rigging polygon", exact_zone.bounds, 3,
                        "Repeated low returns inside the independently mapped parking or rigging polygon.", anchors=1))
            candidates = [Body(**r) for r in proposed]
            accepted = []
            for body in candidates:
                footprint = body.polygon(.64)
                if site.clear(footprint) and model.ground_pose(body, ground) is not None:
                    accepted.append(body)
            placed_here = 0
            for rule in reviewed:
                choices = review.choose_rows(accepted, rule)
                if len(choices) < 2:
                    continue
                for body in choices:
                    footprint = body.polygon(.64)
                    if any(footprint.intersection(old).area > .05 for old in unique):
                        continue
                    ground_record = model.draw(addition, body, ground, label)
                    if ground_record is None:
                        continue
                    unique.append(footprint)
                    placed_here += 1
                    source_counts[body.source["source"]] += 1
                    placed.append({"club": label, "location_id": location_id, "row": rule.name, "review": rule.note,
                                   "source": body.source, "club_documentation": site.documentary,
                                   "clearance_bng": [[round(a, 3), round(b, 3)] for a, b in footprint.exterior.coords],
                                   "centre_bng": [round(body.x, 3), round(body.y, 3)],
                                   "length_m": round(body.whole_length, 2), "width_m": round(body.width, 2),
                                   "height_m": round(body.height, 2), "heading_grid_deg": round((90. - body.angle * 180. / np.pi) % 360., 1),
                                   "nose_observed": not body.uncertain_nose, "detection": body.method,
                                   "profile_score": round(body.score, 3),
                                   "foreground_return_m": round(body.ridge_median, 2),
                                   "surrounding_return_clearance": round(body.flank_clearance, 3),
                                   "end_clearance": round(body.beyond_ends_clearance, 3),
                                   "measured_bare_earth_odn": body.observed_ground_odn,
                                   "measured_grade": body.observed_grade, "installation": ground_record,
                                   "clearance_to_guard_m": {
                                       key: round(float(geometry.distance(footprint)), 2) if not geometry.is_empty else None
                                       for key, geometry in (("mapped flying surfaces", site.flight),
                                                             ("mapped roads", site.road), ("mapped water", site.water))
                                   }})
            if placed_here:
                print(label, placed_here, "trailers", flush=True)
            notes.append({"site": label, "candidate_count": len(proposed), "available_after_ground_clearance": len(accepted),
                          "matched_rows": len(reviewed), "models": placed_here})
    if len(placed) < 2:
        raise ValueError("No coherent parked trailer group cleared the survey and terrain checks")
    dropped = filter_quantized_triangles(addition)
    addition.save(dest)
    index = dest / "Index.bin"
    stats = verify(index)
    geometry = current_geometry(index, placed)
    report = {
        "format": "atlas-gliding-trailer-scenery-v1", "coordinates": "EPSG:27700 and Ordnance Datum metres",
        "index_sha256": sha(index), "scan_sha256": sha(scan_path),
        "club_catalogue_sha256": scan["club_catalogue_sha256"], "terrain_roots": [str(p) for p in native],
        "scope": "Sparse original trailer likenesses fitted to inspected repeated LiDAR returns at club compounds.",
        "compiled": stats, "verified": geometry, "models_by_survey": dict(source_counts),
        "terrain_sources": dict(Counter(t["installation"]["ground_evidence"] for t in placed)),
        "quantized_collinear_triangles_removed": dropped,
        "models_by_club": dict(Counter(t["club"] for t in placed)),
        "attribution": {
            "mapping": "© OpenStreetMap contributors (ODbL). Contains OS data © Crown copyright and database right 2026 (OGL).",
            "paired_height": "UKCEH NERC EDS Environmental Information Data Centre, DataMapWales, Scottish Public Sector LiDAR Dataset, and Environment Agency surveys where documented. Contains public sector information licensed under the Open Government Licence v3.0.",
        },
        "placements": placed,
        "assessment": notes,
    }
    (dest / "audit.json").write_text(json.dumps(report, separators=(",", ":")) + "\n")
    return report


def main():
    args = arguments()
    root = configure(args)
    with TemporaryDirectory(dir=root, prefix=".trailer-stage-") as d:
        stage = Path(d)
        report = compile_addition(args, stage, root)
        for name in ("Index.bin", "audit.json"):
            (stage / name).replace(root / name)
    print(json.dumps({"models": report["models_by_club"], "verified": report["verified"],
                      "bytes": report["compiled"]["bytes"]}, indent=1))


if __name__ == "__main__":
    main()
