"""Read absolute roof levels from the same paired LiDAR as the club plans."""

from collections import OrderedDict
from contextlib import ExitStack
import json
from pathlib import Path

import numpy as np
import rasterio
from rasterio.windows import Window


class HeightInputs:
    def __init__(self, cache, layers):
        self.cache = cache
        self.layers = layers
        self.readers = OrderedDict()
        self.scotland = {}
        catalogue = cache / "scotland" / "footprints.json"
        if catalogue.is_file():
            for record in json.loads(catalogue.read_text()):
                if record["kind"] == "dsm":
                    path = cache / "scotland" / record["path"]
                    self.scotland[record["dataset"], path.name] = path
        self.stack = ExitStack()

    def __enter__(self):
        self.stack.enter_context(rasterio.Env(GDAL_CACHEMAX=72000000))
        return self

    def __exit__(self, *exc):
        for reader in self.readers.values():
            reader.close()
        return self.stack.__exit__(*exc)

    def path(self, identifier):
        evidence = self.layers.get(identifier)
        if not evidence:
            return None, 1.
        family = evidence["family"]
        ground, surface = evidence["source_file"].split(" / ", 1)
        scale = evidence["provenance"]["source_scale_to_metres"]
        if family == "UKCEH 1 m LiDAR":
            path = self.cache / "ceh" / surface
        elif family == "DataMapWales":
            path = self.cache / "wales" / surface
        elif family.startswith("DataMapWales "):
            path = self.cache / "elevation" / "wales" / surface
        elif family == "Environment Agency":
            path = self.cache / "elevation" / surface
        elif family.startswith("Scotland "):
            path = self.scotland.get((family.removeprefix("Scotland "), Path(surface).name))
        else:
            path = None
        return path, scale

    def reader(self, path):
        if path is None or not path.is_file():
            return None
        if path in self.readers:
            self.readers.move_to_end(path)
            return self.readers[path]
        if len(self.readers) >= 10:
            _, reader = self.readers.popitem(last=False)
            reader.close()
        reader = rasterio.open(path, sharing=False)
        if reader.crs.to_epsg() != 27700 or reader.transform.b or reader.transform.d:
            reader.close()
            return None
        self.readers[path] = reader
        return reader

    def roof_levels(self, grid, row):
        if grid is None or row is None:
            return grid
        path, scale = self.path(row["source"])
        reader = self.reader(path)
        if reader is None:
            return grid
        # Positions are the nominal surface raster cell centers in the
        # derived sidecar. Read one small local window from that same DSM.
        resolution = grid["cell_m"]
        east = grid["west"] + (np.arange(grid["cols"]) + .5) * resolution
        north = grid["north"] - (np.arange(grid["rows"]) + .5) * resolution
        cols = np.floor((east - reader.transform.c) / reader.transform.a).astype(int)
        rows = np.floor((north - reader.transform.f) / reader.transform.e).astype(int)
        w, s = int(min(cols)), int(min(rows))
        e, n = int(max(cols)), int(max(rows))
        width, height = e - w + 1, n - s + 1
        if w < 0 or s < 0 or e >= reader.width or n >= reader.height or width * height > 180000:
            return grid
        raw = reader.read(1, window=Window(w, s, width, height),
                          masked=True, out_dtype="float32").filled(np.nan)
        samples = raw[np.ix_(rows - s, cols - w)] * scale
        # Reject if a different raster at the same filename would make the
        # absolute surface incompatible with the recorded paired bare earth.
        terrain = samples - grid["height_m"]
        known = np.isfinite(terrain)
        if known.sum() < 16:
            return grid
        centre = float(row["terrain_m"])
        if abs(float(np.median(terrain[known])) - centre) > 1.55:
            return grid
        return {**grid, "absolute_rel_m": samples - centre, "reference_odn": centre}
