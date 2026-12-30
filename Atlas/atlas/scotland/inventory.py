"""List published Scottish lidar DTM/DSM objects and resolve their National Grid tiles."""
import argparse
import csv
from dataclasses import dataclass
import io
from pathlib import Path
import re
import subprocess
import time
from urllib.parse import urlencode
from xml.etree import ElementTree

ENDPOINT = "https://srsp-open-data.s3.eu-west-2.amazonaws.com/"
DATASETS = (
    "national-lidar-programme", "coastal/coastal-2025-2026",
    "phase-6", "phase-5", "phase-4", "phase-3", "phase-2", "phase-1",
    "orkney-islands-council-23", "outer-hebrides/2019", "hes/luing",
)
NAMESPACE = {"s3": "http://s3.amazonaws.com/doc/2006-03-01/"}
GRID = re.compile(r"^([A-HJ-Z]{2})([0-9]{2}|[0-9]{4})([NS][EW])?(?=[_.-])", re.I)
RESOLUTION = re.compile(r"_(\d+)(CM|M)_", re.I)


def grid_bounds(name):
    match = GRID.match(name)
    if not match:
        raise ValueError(f"Unrecognised grid square: {name}")
    letters, digits, quadrant = match.groups()
    alphabet = "ABCDEFGHJKLMNOPQRSTUVWXYZ"
    first, second = (alphabet.index(letter) for letter in letters.upper())
    x = (first % 5 - 2) * 5 + second % 5
    y = (19 - first // 5 * 5) - second // 5
    size = 100000 // 10 ** (len(digits) // 2)
    half = len(digits) // 2
    x = x * 100000 + int(digits[:half]) * size
    y = y * 100000 + int(digits[half:]) * size
    if quadrant:
        size //= 2
        x += size if quadrant.upper()[1] == "E" else 0
        y += size if quadrant.upper()[0] == "N" else 0
    return (x, y, x + size, y + size)


@dataclass(frozen=True)
class Object:
    key: str
    dataset: str
    kind: str
    bytes: int
    etag: str
    modified: str
    metre: float
    west: int
    south: int
    east: int
    north: int

    @property
    def bounds(self):
        return (self.west, self.south, self.east, self.north)


FIELDS = tuple(Object.__dataclass_fields__)


def rows(path):
    with path.open(newline="") as handle:
        for row in csv.DictReader(handle):
            for name in ("bytes", "west", "south", "east", "north"):
                row[name] = int(row[name])
            row["metre"] = float(row["metre"])
            yield Object(**row)


def atomic_text(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(path.name + ".tmp")
    temporary.write_text(data)
    temporary.replace(path)


def listing(prefix):
    params = {"list-type": "2", "prefix": prefix}
    while True:
        time.sleep(0.20)
        xml = subprocess.check_output(
            ["curl", "-fsS", "--max-time", "30", "--retry", "3",
             ENDPOINT + "?" + urlencode(params)],
        )
        root = ElementTree.fromstring(xml)
        for entry in root.findall("s3:Contents", NAMESPACE):
            yield {child.tag.split("}", 1)[-1]: child.text for child in entry}
        token = root.findtext("s3:NextContinuationToken", namespaces=NAMESPACE)
        if not token:
            return
        params["continuation-token"] = token


def inventory(destination):
    collection = []
    unknown = []
    for dataset in DATASETS:
        for kind in ("dtm", "dsm"):
            count = 0
            for obj in listing(f"lidar/{dataset}/{kind}/"):
                key = obj["Key"]
                name = key.rsplit("/", 1)[-1]
                if not name.lower().endswith((".tif", ".tiff")):
                    continue
                try:
                    bounds = grid_bounds(name)
                    resolution = RESOLUTION.search(name)
                    if not resolution:
                        raise ValueError("Unrecognised resolution")
                    metre = int(resolution[1]) / (100 if resolution[2].upper() == "CM" else 1)
                except ValueError:
                    unknown.append(key)
                    continue
                collection.append(Object(
                    key, dataset, kind, int(obj["Size"]), obj["ETag"].strip('"'),
                    obj["LastModified"], metre, *bounds,
                ))
                count += 1
            print(dataset, kind, count, flush=True)
    buffer = io.StringIO()
    writer = csv.writer(buffer)
    writer.writerow(FIELDS)
    writer.writerows([getattr(obj, name) for name in FIELDS] for obj in collection)
    atomic_text(destination, buffer.getvalue())
    atomic_text(destination.with_name("unparsed-keys.txt"), "\n".join(unknown) + "\n")
    print(f"{len(collection)} indexed, {len(unknown)} unparsed", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    inventory(parser.parse_args().destination)
