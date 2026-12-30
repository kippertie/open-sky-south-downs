"""Regression checks for controlled tags, deduplication and spatial queries."""

from collections import Counter
from contextlib import closing
import json
from pathlib import Path
import sqlite3
import tempfile
import unittest

import shapely as sh

from . import read
from .build import EXACT_DUPLICATES, SCHEMA, STAGE, paired_records, record_fields
from .tags import classify, entrance, fields


class ShopfrontTags(unittest.TestCase):
    def test_public_ground_floor(self):
        self.assertEqual(classify({"amenity": "pub", "historic": "yes"}), ("pub", "amenity:pub"))
        self.assertEqual(classify({"shop": "bakery", "access": "customers", "level": "-1-1"}), ("bakery", "shop:bakery"))
        self.assertEqual(classify({"shop": "general", "building": "terrace"}), ("convenience", "shop:general"))
        for tags in (
            {"access": "private"}, {"access": "private;customers"}, {"location": "online"},
            {"home_business": "yes"}, {"building": "house"}, {"building": "warehouse"},
            {"level": "1;2"}, {"level": "-4--1"}, {"indoor": "yes"}, {"abandoned": "yes"},
            {"disused:shop": "bakery"}, {"mobile": "yes"},
        ):
            with self.subTest(tags=tags):
                self.assertIsNone(classify({"shop": "bakery", **tags}))
        for kind in ("vacant", "disused", "mall", "trade"):
            with self.subTest(kind=kind):
                self.assertIsNone(classify({"shop": kind}))

    def test_physical_values_and_entrance_are_controlled(self):
        self.assertEqual(fields({
            "facade:colour": "#abc", "building:colour": "red", "facade:material": "flint",
            "building:material": "wood", "building:levels": "2", "height": "20 ft",
            "entrance:direction": "NW", "name": "private text", "contact:website": "private text",
            "address": "private text", "brand": "private text", "shop:colour": "blue",
        }), {
            "facade_colour": [170, 187, 204], "facade_material": "flint", "storeys": 2,
            "height_m": 6.096, "entrance_true_deg": 315.,
        })
        self.assertEqual(fields({"facade:colour": "cream"}), {"facade_colour_name": "cream"})
        self.assertEqual(fields({"height": "unknown", "facade:colour": "invented", "direction": "90"}), {})
        self.assertEqual(entrance({"entrance": "main", "direction": "S"}), (2, 180.))
        self.assertIsNone(entrance({"entrance": "yes", "door": "service"}))


class ShopfrontSpatial(unittest.TestCase):
    def test_dedup_retains_multiple_establishments_in_shared_building(self):
        def row(uid, category, role, shape):
            return uid, 1, "test", category, f"shop:{category}", role, "{}", sh.to_wkb(shape)

        with closing(sqlite3.connect(":memory:")) as stage:
            stage.executescript(STAGE)
            stage.executemany("INSERT INTO survey VALUES (?,?,?,?,?,?,?,?)", (
                row("w1", "bakery", "footprint", sh.box(0, 0, 5, 5)),
                row("n1", "bakery", "point", sh.Point(2, 2)),
                row("n2", "bakery", "point", sh.Point(2, 2)),
                row("n3", "grocer", "point", sh.Point(2, 2)),
                row("w2", "supermarket", "site", sh.box(10, 10, 20, 20)),
                row("n4", "supermarket", "point", sh.Point(14, 14)),
                row("w3", "bakery", "footprint", sh.box(20, 20, 25, 25)),
                row("n5", "bakery", "point", sh.Point(21, 21)),
                row("n6", "bakery", "point", sh.Point(22, 22)),
            ))
            stage.executescript(EXACT_DUPLICATES)
            counts = Counter()
            omit, featured = paired_records(stage, counts)
        self.assertEqual(omit, {"n1", "w2"})
        self.assertEqual(set(featured), {"w1"})
        self.assertEqual(counts["points_sharing_area"], 2)

    def test_surveyed_entrance_bearing_is_converted_to_bng(self):
        shape = sh.Point(396040, 82050)
        attrs = {"entrance_e": shape.x, "entrance_n": shape.y, "entrance_true_deg": 45}
        anchor, indexed = record_fields({"uid": "n1", "attributes": json.dumps(attrs)}, None, {}, shape)
        self.assertTrue(anchor.equals(shape))
        self.assertAlmostEqual(json.loads(indexed)["entrance_grid_deg"], 45.04, places=1)

    def test_spatial_reader_does_not_return_internal_source_keys(self):
        polygon = sh.Polygon([(0, 0), (5, 0), (5, 5), (0, 5)], holes=[
            [(1, 1), (4, 1), (4, 4), (1, 4)],
        ])
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "test.sqlite3"
            with closing(sqlite3.connect(path)) as db:
                db.executescript(SCHEMA)
                db.execute("INSERT INTO source VALUES ('test', 'test.osm.pbf', NULL, 1, 'test', '{}')")
                db.execute("INSERT INTO front VALUES (1, 'w1', 'test', 'pub', 'amenity:pub', 'footprint', "
                           "0.5, 2, '{}', ?)", (sh.to_wkb(polygon),))
                db.execute("INSERT INTO front_bbox VALUES (1, 0, 5, 0, 5)")
                db.commit()
            self.assertEqual(read(2, 2, 3, 3, path=path), [])
            self.assertEqual(read(0, 0, .5, .5, kinds="cafe", path=path), [])
            result, = read(0, 0, .5, .5, kinds="pub", path=path)
            self.assertEqual(set(result), {"kind", "role", "anchor_e", "anchor_n", "attributes", "geometry"})
            self.assertTrue(result["geometry"].equals(polygon))


if __name__ == "__main__":
    unittest.main()
