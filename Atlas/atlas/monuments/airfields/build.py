"""Bake verified club scenery into a standalone Atlas monument addition."""

import argparse
import hashlib
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory


ORIGINAL = Path("Open Sky Lasham XC Britain.app/Contents/Resources")


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", type=Path, default=Path(os.environ.get("XC_CACHE", "cache")))
    parser.add_argument("--legacy", type=Path, default=Path(os.environ.get("XC_ORIGINAL", ORIGINAL)))
    parser.add_argument("--marks", type=Path,
                        help="Airfields.tsv used by the production terrain, defaulting to the installed legacy file")
    parser.add_argument("--native", type=Path, action="append",
                        help="Atlas native relief folders by precedence. Defaults to Atlas pack and stage Ridges")
    parser.add_argument("--only", action="append", metavar="CLUB", help="Compile a trial by exact local club name")
    parser.add_argument("--require-perimeters", action="store_true")
    return parser.parse_args()


def setup(options):
    cache = options.cache.resolve(strict=True)
    options.cache = cache
    options.legacy = options.legacy.resolve(strict=True)
    os.environ["XC_CACHE"] = str(cache)
    os.environ["XC_ORIGINAL"] = str(options.legacy)
    for possible in (cache.parent / "pack" / "Atlas", cache.parent / "stage" / "trial"):
        if "ATLAS_PACK" not in os.environ and possible.is_dir() and next(possible.glob("*.dtm"), None):
            os.environ["ATLAS_PACK"] = str(possible)
    return cache


def build(options):
    cache = setup(options)
    from .compile import run
    selected_root = cache / "monuments" / "airfields"
    output = selected_root / "trial" if options.only else selected_root
    output.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output, prefix=".airfields-stage-") as tmp:
        report = run(options, Path(tmp), selected_root)
        for name in ("Index.bin", "exclude.json", "audit.json"):
            (Path(tmp) / name).replace(output / name)
    print(json.dumps({**report["summary"], "output": str(output)}, indent=1))


def main():
    build(arguments())


if __name__ == "__main__":
    main()
