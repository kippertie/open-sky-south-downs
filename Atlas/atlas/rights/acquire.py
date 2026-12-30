#!/usr/bin/env python3
"""Acquire ROWMaps council datasets only when the authority page explicitly says OGL v2 or v3."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import re
import threading
import time
from concurrent.futures import ThreadPoolExecutor, as_completed
from html.parser import HTMLParser
from pathlib import Path
from urllib.error import HTTPError, URLError
from urllib.request import Request, urlopen


BASE = "https://www.rowmaps.com/jsons/"
UA = "OpenSky-Atlas-rights-supplement/1.0 (local open-data build)"
TIMEOUT = 30
MAX_SOURCE_BYTES = 17 * 1024**3  # Reserve 3 GiB for indexed output and temporary state.
_TOTAL_LOCK = threading.Lock()
_TOTAL_BYTES = 0
_RESERVED_BYTES = 0


class _Links(HTMLParser):
    def __init__(self) -> None:
        super().__init__()
        self.links: list[tuple[str, str]] = []
        self._index: int | None = None

    def handle_starttag(self, tag: str, attrs: list[tuple[str, str | None]]) -> None:
        if tag.lower() != "a":
            return
        href = dict(attrs).get("href") or ""
        self.links.append((href, ""))
        self._index = len(self.links) - 1

    def handle_data(self, data: str) -> None:
        if self._index is not None:
            href, text = self.links[self._index]
            self.links[self._index] = href, text + data

    def handle_endtag(self, tag: str) -> None:
        if tag.lower() == "a":
            self._index = None


def _get(url: str) -> bytes:
    request = Request(url, headers={
        "User-Agent": UA,
        "Accept": "text/html,application/json,*/*",
        "Connection": "close",
    })
    with urlopen(request, timeout=TIMEOUT) as response:
        return response.read()


def authority_pages() -> list[dict[str, str]]:
    parser = _Links()
    parser.feed(_get(BASE).decode("utf-8", "replace"))
    out = []
    seen = set()
    for href, name in parser.links:
        match = re.fullmatch(r"([A-Z0-9]{2})/", href.strip())
        if match and match.group(1) not in seen:
            code = match.group(1)
            out.append({"code": code, "name": " ".join(name.split()), "url": BASE + code + "/"})
            seen.add(code)
    return out


def inspect(authority: dict[str, str]) -> dict:
    """Get one small official folder page and retain its licensing evidence."""
    page = _get(authority["url"]).decode("utf-8", "replace")
    parser = _Links()
    parser.feed(page)
    files = {}
    for href, _ in parser.links:
        match = re.fullmatch(r"mutated([1-4])\.json", href.strip())
        if match:
            files[int(match.group(1))] = authority["url"] + href.strip()
    linked_versions = sorted({
        int(match.group(1)) for href, _ in parser.links
        if (match := re.search(r"open-government-licence/version/([23])(?:/|$)",
                               href.lower().replace("%2f", "/")))
    })
    text_versions = sorted({int(match.group(1)) for match in re.finditer(
        r"Open\s+Government\s+Licence\s+v?([23])(?:\.0)?", page, re.I)})
    versions = sorted(set(linked_versions) | set(text_versions))
    explicit_ogl = bool(versions)
    return {
        **authority,
        "eligible": explicit_ogl,
        "licence_evidence": (
            "Authority folder page links the Open Government Licence v" + ",v".join(map(str, linked_versions))
            if linked_versions else
            "Open Government Licence v" + ",v".join(map(str, text_versions)) + " stated on the authority folder page"
            if explicit_ogl else
            "No explicit OGL v2/v3 statement on the authority folder page"
        ),
        "licence_versions": versions,
        "files": {str(k): v for k, v in sorted(files.items())},
    }


def _download_file(item: dict, raw: Path) -> dict:
    global _TOTAL_BYTES, _RESERVED_BYTES
    authority, route_type, url = item["authority"], item["route_type"], item["url"]
    folder = raw / authority["code"]
    folder.mkdir(parents=True, exist_ok=True)
    dest = folder / f"mutated{route_type}.json"
    tmp = dest.with_suffix(dest.suffix + ".part")
    reservation = 0
    if dest.is_file():
        data = dest.read_bytes()
    else:
        last_error = None
        for attempt in range(3):
            try:
                request = Request(url, headers={
                    "User-Agent": UA, "Accept": "application/json,*/*", "Connection": "close",
                })
                with urlopen(request, timeout=TIMEOUT) as response:
                    limit = int(response.headers.get("Content-Length") or 0)
                    reserve = limit or MAX_SOURCE_BYTES
                    with _TOTAL_LOCK:
                        if _TOTAL_BYTES + _RESERVED_BYTES + reserve > MAX_SOURCE_BYTES:
                            return {"authority": authority["code"], "route_type": route_type,
                                    "url": url, "status": "cache_budget_exceeded",
                                    "bytes_total": _TOTAL_BYTES, "bytes_expected": reserve}
                        _RESERVED_BYTES += reserve
                    reservation = reserve
                    with tmp.open("wb") as out:
                        digest = hashlib.sha256()
                        size = 0
                        while chunk := response.read(1024 * 1024):
                            size += len(chunk)
                            if size > reserve:
                                raise ValueError("source response exceeded reserved cache size")
                            out.write(chunk)
                            digest.update(chunk)
                tmp.replace(dest)
                data = dest.read_bytes()
                last_error = None
                break
            except (HTTPError, URLError, TimeoutError, OSError, ValueError) as exc:
                if reservation:
                    with _TOTAL_LOCK:
                        _RESERVED_BYTES -= reservation
                    reservation = 0
                last_error = exc
                tmp.unlink(missing_ok=True)
                if attempt < 2:
                    time.sleep(1.0 + attempt * 2.0)
        if last_error is not None:
            return {"authority": authority["code"], "route_type": route_type, "url": url,
                    "status": "download_error", "error": str(last_error)}

    try:
        obj = json.loads(data)
    except Exception as exc:
        dest.unlink(missing_ok=True)
        if reservation:
            with _TOTAL_LOCK:
                _RESERVED_BYTES -= reservation
        return {"authority": authority["code"], "route_type": route_type, "url": url,
                "status": "invalid_json", "error": str(exc)}
    if obj.get("type") != "FeatureCollection" or not isinstance(obj.get("features"), list):
        dest.unlink(missing_ok=True)
        if reservation:
            with _TOTAL_LOCK:
                _RESERVED_BYTES -= reservation
        return {"authority": authority["code"], "route_type": route_type, "url": url,
                "status": "invalid_feature_collection"}
    features = obj["features"]
    attributions = sorted({str((f.get("properties") or {}).get("Attribution", "")).strip()
                           for f in features if (f.get("properties") or {}).get("Attribution")})
    # ROWMaps stores the full attribution on the first feature only. The
    # authority page is the OGL evidence; the feature property is the data
    # attribution and need not repeat the licence title.
    first_attribution = str((features[0].get("properties") or {}).get("Attribution", "")).strip() if features else ""
    if not features:
        dest.unlink(missing_ok=True)
        if reservation:
            with _TOTAL_LOCK:
                _RESERVED_BYTES -= reservation
        return {"authority": authority["code"], "route_type": route_type, "url": url,
                "status": "empty_route_file", "features": 0, "observed_attributions": 0}
    if not first_attribution:
        dest.unlink(missing_ok=True)
        if reservation:
            with _TOTAL_LOCK:
                _RESERVED_BYTES -= reservation
        return {"authority": authority["code"], "route_type": route_type, "url": url,
                "status": "missing_embedded_attribution", "features": len(features),
                "observed_attributions": len(attributions)}
    checksum = hashlib.sha256(data).hexdigest()
    dest.write_bytes(data)
    if reservation:
        with _TOTAL_LOCK:
            _RESERVED_BYTES -= reservation
            _TOTAL_BYTES += len(data)
    return {
        "authority": authority["code"], "authority_name": authority["name"],
        "route_type": route_type, "url": url, "path": str(dest),
        "sha256": checksum, "bytes": len(data), "features": len(features),
        "attribution": first_attribution, "attributions": attributions,
        "attribution_variants": len(attributions),
        "status": "accepted",
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=None)
    parser.add_argument("--jobs", type=int, default=2, choices=range(1, 3))
    parser.add_argument("--inventory-only", action="store_true")
    args = parser.parse_args()
    root = args.cache or Path(__file__).resolve().parents[2] / "cache" / "rights"
    raw = root / "raw"
    root.mkdir(parents=True, exist_ok=True)

    pages = authority_pages()
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        authorities = list(pool.map(inspect, pages))
    eligible = [a for a in authorities if a["eligible"]]
    inventory = {
        "index": BASE, "index_claim": "ROWMaps lists these authority datasets as open-licensed",
        "authority_count": len(authorities), "explicit_ogl_authorities": len(eligible),
        "authorities": authorities,
    }
    manifest_path = root / "authority_manifest.json"
    manifest_path.write_text(json.dumps(inventory, ensure_ascii=False, indent=2) + "\n")
    print(f"ROWMaps authorities: {len(authorities)}; explicit OGL v2/v3 folder pages: {len(eligible)}", flush=True)
    if args.inventory_only:
        return 0

    global _TOTAL_BYTES, _RESERVED_BYTES
    _TOTAL_BYTES = sum(p.stat().st_size for p in raw.rglob("*") if p.is_file() and not p.name.endswith(".part"))
    _RESERVED_BYTES = 0

    jobs = [
        {"authority": a, "route_type": int(k), "url": url}
        for a in eligible for k, url in a["files"].items()
    ]
    results = []
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = [pool.submit(_download_file, item, raw) for item in jobs]
        for number, future in enumerate(as_completed(futures), 1):
            result = future.result()
            results.append(result)
            if number % 20 == 0 or number == len(futures):
                accepted = sum(x.get("status") == "accepted" for x in results)
                byte_total = sum(x.get("bytes", 0) for x in results)
                print(f"sources {number}/{len(futures)}; accepted={accepted}; bytes={byte_total:,}", flush=True)
    results.sort(key=lambda x: (x["authority"], x["route_type"]))
    credits = {
        "built_from": "ROWMaps GeoJSON files from authority folder pages that explicitly state OGL v2 or v3",
        "sources": [x for x in results if x.get("status") == "accepted"],
        "rejected_or_failed": [x for x in results if x.get("status") != "accepted"],
    }
    (root / "source_credits.json").write_text(json.dumps(credits, ensure_ascii=False, indent=2) + "\n")
    print(f"accepted source files={len(credits['sources'])}; bytes={sum(x['bytes'] for x in credits['sources']):,}; "
          f"files without embedded attribution={len([x for x in results if x.get('status')=='missing_ogl_attribution'])}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
