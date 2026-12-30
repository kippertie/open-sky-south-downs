"""Resumable acquisition of EA WCS terrain and first-return for a local build.

Input is a two-column SW-corner CSV or a BNG extent, or JSON pairs for 12 km blocks. Each 6 km block is
requested with 80 m of actual survey around it for seamless filtering.
The British National Grid native WCS grid is resampled by DEFRA to 5 m,
matching Tools/LashamSurvey.py's scale and approach. No local reprojection.
This is a command-line acquisition tool. The simulator has no dependency on it.

Sources and conditions:
https://environment.data.gov.uk/dataset/13787b9a-26a4-4775-8523-806d13af58fc
https://environment.data.gov.uk/dataset/df4e3ec3-315e-48aa-aaaf-b5ae74d7b2bb
© Environment Agency copyright and/or database right 2022. All rights reserved.
Contains public sector information licensed under the Open Government Licence v3.0.
https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/
https://dsp.environment.data.gov.uk/support/faqs/275808874/1169555459
"""
import argparse
import csv
import hashlib
import json
import os
import shutil
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime, timezone
from email.utils import parsedate_to_datetime
from pathlib import Path

import numpy as np
import rasterio
import requests
from heights import BANDS, PAD, PX, STEP, E0, N0, check_grid, lower, path_for, valid

LAYERS = {
    "dtm": ("digital-terrain-model-dtm", "13787b9a-26a4-4775-8523-806d13af58fc__Lidar_Composite_Elevation_DTM_1m"),
    "first": ("digital-surface-model-first-return-dsm", "df4e3ec3-315e-48aa-aaaf-b5ae74d7b2bb__Lidar_Composite_Elevation_FZ_DSM_1m"),
}
_gate = threading.Lock()
_next = 0.
_local = threading.local()


def url(band, x, y):
    layer, key = LAYERS[band]
    # The first-return service ends one metre beyond a 5 m grid
    # boundary. Request the last whole row instead of distorting 376 rows.
    top = min(y+STEP+PAD,657600) if band=="first" else y+STEP+PAD
    return (f"https://environment.data.gov.uk/spatialdata/lidar-composite-{layer}-1m/wcs?"
            f"request=GetCoverage&service=WCS&version=2.0.1&coverageId={key}"
            f"&subset=E({x-PAD},{x+STEP+PAD})&subset=N({y-PAD},{top})"
            "&scaleFactor=0.2&format=image%2Ftiff")


def wait_turn(delay=0):
    global _next
    with _gate:
        if delay:
            _next = max(_next, time.monotonic() + delay)
        else:
            time.sleep(max(0., _next-time.monotonic()))
            _next = time.monotonic() + 6.25  # at most 10 starts/minute including retries


def retry_after(value):
    if not value:
        return 0
    try:
        return float(value)
    except ValueError:
        return max(0., parsedate_to_datetime(value).timestamp()-time.time())


def atomic_json(path, item):
    tmp = path.with_suffix(".tmp")
    tmp.write_text(json.dumps(item, sort_keys=True)+"\n")
    tmp.replace(path)


def validate(path, band, x, y):
    with rasterio.open(path) as src:
        check_grid(src, x, y)
        a = src.read(1)
        good = valid(a)
        if src.nodata is not None:
            good &= a != src.nodata
        count = int(good.sum())
        lo, hi = (float(np.min(a[good])), float(np.max(a[good]))) if count else (None, None)
    with path.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    return dict(type=band, west=x, south=y, bytes=path.stat().st_size,
                valid=count, n=PX**2, minimum=lo, maximum=hi, sha256=digest, url=url(band, x, y))


def normalise_return(raw, band, x, y):
    """Only expand at the confirmed edges of each EA coverage.

    The 2022 first-return composite starts at E133000, N11000.
    Both bands end at E656000 near the eastern tip of Suffolk.
    Keep the delivered samples on their exact 5 m grid. Fill only the
    outside of the source with NoData. Never invent a 0 m elevation.
    """
    w,b=x-PAD,y-PAD
    top=y+STEP+PAD
    left=max(133000,w) if band=="first" else w
    bottom=max(11000,b) if band=="first" else b
    right=min(x+STEP+PAD,656000)
    north=min(top,657600) if band=="first" else top
    if (left,bottom,right,north)==(w,b,x+STEP+PAD,top):
        return raw, {}
    col=(left-w)//5
    nc=(right-left)//5
    row=(top-north)//5
    nr=(north-bottom)//5
    with rasterio.open(raw) as src:
        if src.shape==(PX,PX):return raw,{}
        if (nc<1 or nr<1 or src.shape!=(nr,nc) or src.count!=1 or
            src.dtypes!=("float32",) or src.crs is None or src.crs.to_epsg()!=27700
            or not src.transform.almost_equals(rasterio.Affine(5,0,left,0,-5,north),precision=1.e-6)
            or src.nodata is None or src.nodata>=-400):
            raise ValueError("Unsupported clipped coverage "+str(src.bounds))
        q=np.full((PX,PX),src.nodata,np.float32)
        pixels=src.read(1)
        q[row:row+nr,col:col+nc]=pixels
        nodata=src.nodata
        bounds=list(src.bounds)
        if any(np.any(valid(area))for area in (q[:,:col],q[:,col+nc:],q[:row],q[row+nr:])):raise ValueError("Unexpected padding")
    expanded=raw.with_suffix(".aligned")
    with rasterio.open(expanded,"w",driver="GTiff",width=PX,height=PX,count=1,
              dtype="float32",crs="EPSG:27700",nodata=nodata,compress="deflate",predictor=3,
              transform=rasterio.Affine(5,0,w,0,-5,top))as dst:
        dst.write(q,1)
    with rasterio.open(expanded) as src:
        check_grid(src,x,y)
        if not np.array_equal(src.read(1),q,equal_nan=True):raise ValueError("Coverage clipping changed values")
    return expanded,dict(coverage_bounds=bounds,padded_pixels=PX**2-nr*nc,
                     original_sha256=hashlib.sha256(raw.read_bytes()).hexdigest())

def publish(raw,band,x,y):
    path,info=normalise_return(raw,band,x,y)
    record=validate(path,band,x,y)
    record.update(info)
    record["retrieved_utc"]=datetime.fromtimestamp(raw.stat().st_mtime,timezone.utc).isoformat(timespec="seconds")
    final=path_for(raw.parent,band,x,y)
    if path!=raw:
        # Keep the clipped original with its own checksum for auditing.
        raw.replace(final.with_suffix(".edge-source"))
    path.replace(final)
    atomic_json(final.with_suffix(".json"),record)
    return record

def get(root, band, x, y, tries, audit):
    source = url(band, x, y)
    final = path_for(root, band, x, y)
    meta = final.with_suffix(".json")
    if final.is_file():
        try:
            old = json.loads(meta.read_text()) if meta.is_file() else {}
            if not audit and old.get("bytes") == final.stat().st_size and old.get("url") == source:
                return "cached", old
            record = validate(final, band, x, y)
            if old and (old.get("sha256") != record["sha256"] or old.get("url") != source):
                raise IOError("Checksum or source disagrees with prior record")
            if not old:
                atomic_json(meta, record)
            return "checked", record
        except Exception as exc:
            print("Reacquiring", final.name, repr(exc), flush=True)
    if not hasattr(_local, "session"):
        _local.session = requests.Session()
        _local.session.headers["User-Agent"] = "OpenSkyScenery/1.0 (offline terrain build)"
    raw = final.with_suffix(".partial")
    for attempt in range(tries):
        if not root.is_dir() or shutil.disk_usage(root).free < 4*1024**3:
            raise IOError("Cache inaccessible or under 4 GiB free")
        wait_turn()
        try:
            with _local.session.get(source, timeout=(14, 140), stream=True) as r:
                if r.status_code in (429, 503):
                    delay = max(100*2**attempt, retry_after(r.headers.get("Retry-After")))
                    print(f"HTTP {r.status_code}, delaying all requests for {delay:.1f}s", flush=True)
                    wait_turn(delay)
                r.raise_for_status()
                if "tif" not in r.headers.get("Content-Type", "").lower():
                    raise IOError("Non-TIFF WCS response: "+next(r.iter_content(480), b"").decode(errors="replace"))
                with raw.open("wb") as f:
                    for data in r.iter_content(262144):
                        f.write(data)
                        if f.tell() > 25*1024**2:
                            raise IOError("Oversized response")
            return "downloaded", publish(raw,band,x,y)
        except (requests.RequestException, OSError, ValueError, rasterio.errors.RasterioError) as exc:
            print("Retry", final.name, attempt+1, repr(exc), flush=True)
            if attempt == tries-1:
                raise
            time.sleep(min(150, 7*2**attempt))


def blocks(args):
    if args.tiles:
        seen = set()
        if args.tiles.suffix == ".json":
            for sw in json.loads(args.tiles.read_text()):
                x, y = map(int, sw)
                if lower(x,y) != (x,y):
                    raise ValueError(f"Expected origin ({E0},{N0}) + n*{STEP}: {(x,y)}")
                for dy in (0, STEP):
                    for dx in (0, STEP):
                        corner = x+dx, y+dy
                        if corner not in seen:
                            seen.add(corner)
                            yield corner
            return
        with args.tiles.open() as f:
            for row in csv.reader(f):
                if not row or row[0].startswith("#"):
                    continue
                if not row[0].strip().isdigit() and not seen:
                    continue
                x, y = map(int, row[:2])
                if lower(x,y) != (x,y):
                    raise ValueError(f"Expected origin ({E0},{N0}) + n*{STEP}: {(x,y)}")
                if (x,y) not in seen:
                    seen.add((x,y))
                    yield x,y
    else:
        west, south, east, north = args.bbox
        wx, sy = lower(west, south)
        region = [(x,y) for y in range(sy,north,STEP) for x in range(wx,east,STEP)]
        yield from sorted(region, key=lambda ij: (ij[0]+STEP/2-467000)**2 + (ij[1]+STEP/2-144000)**2)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    g = p.add_mutually_exclusive_group(required=True)
    g.add_argument("--bbox", type=int, nargs=4, metavar=("W","S","E","N"))
    g.add_argument("--tiles", type=Path)
    p.add_argument("--tries", type=int, default=5)
    p.add_argument("--audit", action="store_true", help="Reread cached pixels and compare SHA-256")
    p.add_argument("--bands", nargs="+", choices=BANDS, default=BANDS)
    a = p.parse_args()
    if not a.root.is_dir():
        p.error("Create the destination on the mounted data drive first")
    tasks = [(band, x, y) for x, y in blocks(a) for band in a.bands]
    if not tasks or a.tries <= 0:
        p.error("Need at least one tile and one try")
    # Wait for any small, separately authorised 1 m survey job on this
    # connection. Bound the lease so an interrupted job cannot stall a build.
    marker=Path(__file__).with_name("landmarks.running")
    while marker.is_file():
        try:age=time.time()-marker.stat().st_mtime
        except FileNotFoundError:break
        if age>300:break
        time.sleep(4.)
    print(f"Starting {len(tasks)} coverage files with maximum 2 concurrent requests", flush=True)
    failed, done, reused, start = [], 0, 0, time.monotonic()
    with ThreadPoolExecutor(2) as pool:
        jobs = {pool.submit(get, a.root, *task, a.tries, a.audit):task for task in tasks}
        for f in as_completed(jobs):
            done += 1
            try:
                how, rec = f.result()
                reused += how != "downloaded"
                if how == "downloaded" or done % 50 == 0 or done == len(tasks):
                    print(datetime.now().isoformat(timespec="seconds"), f"{done}/{len(tasks)}",
                          how, *jobs[f], f"{rec['valid']/rec['n']*100:.4f}% valid",
                          f"{time.monotonic()-start:.1f}s", flush=True)
            except Exception as exc:
                failed.append(jobs[f])
                print("ERROR", *jobs[f], repr(exc), flush=True)
    print(f"Summary {done-len(failed)} good ({reused} reused), {len(failed)} failed", failed, flush=True)
    return int(bool(failed))


if __name__ == "__main__":
    sys.exit(main())
