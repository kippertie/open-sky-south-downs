"""Check cached survey tiles, their replicated 160 m joins and valid area.

The cache log is append-only, keyed by source digest and modification time.
Delete it or use --fresh to repeat all reads. Only native 6 km interiors count
toward totals. A missing cell in either band remains marked missing.
"""
import argparse
import hashlib
import json
import time
from pathlib import Path

import numpy as np
import rasterio

from collect import blocks, url
from heights import BANDS, PAD, RES, STEP, blank_panel, check_grid, path_for, valid

R = PAD//RES
INNER = np.s_[R:-R,R:-R]


def fingerprint(p):
    return [p.stat().st_size, p.stat().st_mtime_ns]


def check(root, x, y, old=None):
    names = [path_for(root, kind, x, y) for kind in BANDS]
    stamps = [fingerprint(p) for p in names]
    metadata = [json.loads(p.with_suffix(".json").read_text()) for p in names]
    digests = [m["sha256"] for m in metadata]
    blank = [k for k,m in zip(BANDS,metadata) if blank_panel(m)]
    if (old is not None and old["stamps"] == stamps and old["sha256"] == digests and
        old.get("blank",[]) == blank):
        return old
    sides = {}
    raw_sides = {}
    chunks = []
    for kind, p, record in zip(BANDS, names, metadata):
        if record["url"] != url(kind, x, y):
            raise ValueError(f"Source mismatch {p}")
        with p.open("rb") as f:
            if hashlib.file_digest(f, "sha256").hexdigest() != record["sha256"]:
                raise ValueError(f"Changed digest {p}")
        with rasterio.open(p) as src:
            check_grid(src, x, y)
            a = src.read(1)
            usable = valid(a) & (a != src.nodata)
            if int(usable.sum()) != record["valid"]:
                raise ValueError(f"Coverage does not match record {p}")
            a[~usable] = np.nan
        def borders():
            for side, strip in zip('wens', (a[:,:2*R], a[:,-2*R:], a[:2*R,:], a[-2*R:,:])):
                yield kind+side,hashlib.sha256(strip.astype("<f4",copy=False).tobytes()).hexdigest()
        if kind in blank:
            if a.any():raise ValueError(f"Nonzero data in empty panel {p}")
            raw_sides.update(borders())
            a.fill(np.nan)
        sides.update(borders())
        chunks.append(a[INNER])
    dem, top = chunks
    delta = top - dem
    ok_dem = np.isfinite(dem)
    ok_top = np.isfinite(top)
    return dict(x=x, y=y, stamps=stamps, sha256=digests, edges=sides, blank=blank,raw_zero_edges=raw_sides,
                dtm=int(ok_dem.sum()), first=int(ok_top.sum()),
                both=int((ok_dem & ok_top).sum()), n=dem.size,
                over2m=int((delta>=2).sum()), over40m=int((delta>40).sum()),
                underMinus1m=int((delta < -1).sum()),
                high=float(np.nanmax(dem)) if ok_dem.any() else None,
                low=float(np.nanmin(dem)) if ok_dem.any() else None)


def summary(cache, coords):
    joins = 0
    diff = []
    raw = []
    rows = [cache[xy] for xy in coords if xy in cache]
    missing = [xy for xy in coords if xy not in cache]
    for r in rows:
        x,y = r["x"],r["y"]
        for dx,dy,edge,other in ((STEP,0,'e','w'),(0,STEP,'n','s')):
            neighbor=cache.get((x+dx,y+dy))
            if neighbor and (x+dx,y+dy) in coords:
                joins += 1
                for k in BANDS:
                    if r["edges"][k+edge] != neighbor["edges"][k+other]:
                        diff.append((x,y,edge,k))
                    left=r.get("raw_zero_edges",{}).get(k+edge,r["edges"][k+edge])
                    right=neighbor.get("raw_zero_edges",{}).get(k+other,neighbor["edges"][k+other])
                    if left!=right:raw.append((x,y,edge,k))
    stats = {k:sum(r[k] for r in rows) for k in ("n","dtm","first","both","over2m","over40m","underMinus1m")}
    return {"requested":len(coords), "checked":len(rows), "tile_pairs_missing":missing,
            "neighbor_joins":joins, "nonidentical_bands":diff, "interior_samples":stats,
            "raw_nonidentical_bands":raw,
            "all_zero_responses":[[r["x"],r["y"],k] for r in rows for k in r.get("blank",[])],
            "verified_bytes":sum(sum(stamp[0] for stamp in r["stamps"]) for r in rows),
            "ground_range_metres":[min((r["low"] for r in rows if r["low"] is not None),default=None),
                                    max((r["high"] for r in rows if r["high"] is not None),default=None)],
            "partial_coverage":[[r["x"],r["y"],r["dtm"],r["first"],r["both"]] for r in rows if r["both"]!=r["n"]]}


def process(a):
    cache = {}
    if a.cache.exists() and not a.fresh:
        for line in a.cache.read_text().splitlines():
            try:
                rec = json.loads(line)
                cache[rec["x"],rec["y"]] = rec
            except ValueError:
                continue
    while True:
        coords = set(blocks(a))
        verified = {}
        with a.cache.open("a") as log:
            for xy in sorted(coords):
                if not all(path_for(a.root, k, *xy).with_suffix(".json").exists() for k in BANDS):
                    continue
                rec = check(a.root,*xy,cache.get(xy))
                if rec is not cache.get(xy):
                    log.write(json.dumps(rec, separators=(",",":"))+"\n")
                    log.flush()
                    cache[xy]=rec
                verified[xy]=rec
        state = summary(verified,coords)
        tmp = a.out.with_suffix(".partial")
        tmp.write_text(json.dumps(state,indent=2)+"\n")
        tmp.replace(a.out)
        print(time.strftime("%Y-%m-%d %H:%M:%S"),state["checked"],"/",state["requested"],
              "verified,", state["neighbor_joins"],"joins,",len(state["nonidentical_bands"]),
              "nonidentical,",len(state["partial_coverage"]),"partial",flush=True)
        if not a.interval or state["checked"] == state["requested"]:
            return int(bool(state["nonidentical_bands"] or state["tile_pairs_missing"]))
        time.sleep(a.interval)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--tiles", required=True, type=Path)
    parser.add_argument("--cache", default=Path("audit.jsonl"), type=Path)
    parser.add_argument("--out", default=Path("status.json"), type=Path)
    parser.add_argument("--fresh", action="store_true")
    parser.add_argument("--interval", type=float, default=0)
    raise SystemExit(process(parser.parse_args()))
