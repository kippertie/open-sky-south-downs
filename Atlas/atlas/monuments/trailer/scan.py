"""Survey marked gliding sites for credible parked trailer rows."""

from __future__ import annotations

import argparse
from contextlib import closing
from dataclasses import asdict
from datetime import datetime, timezone
import hashlib
import json
import os
from pathlib import Path

from ...clubs import club_catalogue as clubs
from ..airfields.build import ORIGINAL
from . import mapping, survey


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def arguments():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--cache", type=Path, default=Path(os.environ.get("XC_CACHE", "cache")))
    p.add_argument("--legacy", type=Path, default=Path(os.environ.get("XC_ORIGINAL", ORIGINAL)))
    p.add_argument("--layers", type=Path, default=Path("layers"))
    p.add_argument("--only", action="append", metavar="CLUB", help="Restrict a trial to named gliding fields")
    return p.parse_args()


def configure(opts):
    opts.cache = opts.cache.resolve(strict=True)
    opts.legacy = opts.legacy.resolve(strict=True)
    opts.layers = opts.layers.resolve(strict=True)
    os.environ["XC_CACHE"] = str(opts.cache)
    os.environ["XC_ORIGINAL"] = str(opts.legacy)
    return opts.cache / "monuments" / "trailer"


def scan(opts):
    root = configure(opts)
    from ..airfields.selection import Legacy
    from . import detect, plan
    catalogue = opts.cache / "clubs" / "clubs.sqlite3"
    predecessor = opts.cache / "monuments" / "airfields" / "audit.json"
    mapping_path = root / "mapping.json.gz"
    records = mapping.read(mapping_path)
    db_sha = sha(catalogue)
    if db_sha != records["inputs"]["clubs"]:
        raise ValueError("Trailer mapping extraction must use the current club catalogue")
    previous = plan.stored_props(predecessor)
    mapped_parking = plan.stored_mapping(records)
    have = set()
    requested = {name.casefold() for name in opts.only or ()}
    legacy = Legacy(opts.legacy)
    entries = []
    with closing(clubs.connect(catalogue)) as db, survey.Surveys(opts.cache) as scans:
        for ident in clubs.site_list(db):
            label = ident["label"]
            if requested and label.casefold() not in requested:
                continue
            have.add(label.casefold())
            for location in clubs.locations(db, ident["code"]):
                site, reason = plan.new_site(db, label, location, legacy, mapped_parking.get(location["id"], ()),
                                             previous, opts.layers)
                if site is None:
                    entries.append({"club": label, "id": location["id"], "result": reason})
                    continue
                proposals = []
                assessments = []
                sample_bounds = site.area.buffer(4.).bounds
                for patch in scans.iter_patches(sample_bounds):
                    shapes, coverage = detect.isolate(site, patch)
                    assessments.append({"survey": patch.describe(), "coverage": coverage,
                                        "candidate_footprints": len(shapes)})
                    proposals.extend(shapes)
                proposals = detect.deduplicate(proposals)
                groups = detect.rows(site, proposals)
                output = [{"layout": key, "evidence": evidence, "members": [asdict(a) for a in members]}
                          for members, evidence, key in groups]
                entries.append({"club": label, "id": location["id"], "sample_window": list(sample_bounds),
                                "documentary": site.documentary, "explicit_map": [
                                   [uid, role] for uid, role, _ in mapped_parking.get(site.id, ())
                                   if role in ("trailer_parking", "general_trailer_parking", "rigging")],
                                "survey_windows": assessments, "candidates": [asdict(a) for a in proposals],
                                "rows": output,
                                "result": "corroborated low elongated objects" if groups else "no corroborated row"})
                if groups or proposals:
                    print(label, len(proposals), "candidate footprints,", len(groups), "corroborated rows", flush=True)
    if requested - have:
        raise ValueError(f"Unknown club names: {', '.join(sorted(requested - have))}")
    data = {"utc": datetime.now(timezone.utc).isoformat(timespec="seconds"), "club_catalogue_sha256": db_sha,
            "mapped_context_sha256": sha(mapping_path), "airfields_audit_sha256": sha(predecessor),
            "configuration": "native paired LiDAR, mapped landing envelope and ground objects", "locations": entries}
    output = root / ("scan-trial.json" if requested else "scan.json")
    part = output.with_suffix(".partial")
    part.write_text(json.dumps(data, separators=(",", ":")) + "\n")
    part.replace(output)
    print("Scanned", len(entries), "locations.", sum(bool(row.get("rows")) for row in entries), "sites with corroborated rows.", flush=True)
    return output


if __name__ == "__main__":
    scan(arguments())
