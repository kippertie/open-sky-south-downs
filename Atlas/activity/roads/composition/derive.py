#!/usr/bin/env python3
"""Summarize UK licensed stock, GB road mileage and GB MOT colour by vehicle group."""

import argparse
import csv
from collections import Counter, defaultdict
from hashlib import file_digest, sha256
import json
from pathlib import Path
import re
import sys
from xml.etree import ElementTree
from zipfile import ZipFile
from zlib import crc32


LICENCE = "https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/"
STOCK_PAGE = "https://www.gov.uk/government/statistical-data-sets/vehicle-licensing-statistics-data-files"
STOCK_CSV = "https://assets.publishing.service.gov.uk/media/6aad4b12086ce7c57b8186f3/df_VEH0120_UK.csv"
HEAVY_CSV = "https://assets.publishing.service.gov.uk/media/69ef3f04ed93f72cf816340e/df_VEH0520.csv"
TRAFFIC_PAGE = "https://www.gov.uk/government/statistical-data-sets/road-traffic-estimates-tra"
TRAFFIC_ODS = "https://assets.publishing.service.gov.uk/media/6a0b7be9f7c2e79c33db9143/tra0104-miles-by-vehicle-and-road-type.ods"
MOT_PAGE = "https://open.data.dvsa.gov.uk/mot-anonymised/index.html"
MOT_ARCHIVE = "https://edh-dvsa-data-gov-uk-files-prod.s3.eu-west-1.amazonaws.com/dft_test_result_extracts_2025.zip"
MOT_MONTH_CRC = {"2025-04": 0xC5D4EC6A, "2025-10": 0x20D88A0D}

STOCK_PERIOD = "2026 Q2"
MATCH_PERIOD = "2025 Q2"
MAKE_ALIASES = {"MERCEDES-BENZ": "MERCEDES", "MERCEDES BENZ": "MERCEDES", "VW": "VOLKSWAGEN"}
CAR = "Cars"
VAN = "Light goods vehicles"
MOTORCYCLE = "Motorcycles"
MOT_FIELDS = (
    "test_id vehicle_id test_date test_class_id test_type test_result test_mileage postcode_area "
    "make model colour fuel_type cylinder_capacity first_use_date completed_date"
).split()


def file_sha256(path):
    with path.open("rb") as source:
        return file_digest(source, "sha256").hexdigest()


def proportion(counts):
    total = sum(counts.values())
    return {key: round(v / total, 6) for key, v in counts.items()} if total else {}


def name(text):
    return re.sub(r"[^A-Z0-9]+", " ", text.upper()).strip()


def counted_stock(path):
    totals = Counter()
    car_models = Counter()
    motorcycle_makes = Counter()
    pickup_models = Counter()
    california_models = Counter()
    exact_variants = defaultdict(Counter)
    generic_models = defaultdict(Counter)
    with path.open(encoding="utf-8-sig", newline="") as source:
        for row in csv.DictReader(source):
            if row["LicenceStatus"] != "Licensed":
                continue
            body, make, generic, model = (row[field] for field in ("BodyType", "Make", "GenModel", "Model"))
            latest = int(row[STOCK_PERIOD])
            historical = int(row[MATCH_PERIOD])
            totals[body] += latest
            if latest and body == CAR:
                car_models[generic] += latest
            if latest and body == MOTORCYCLE:
                motorcycle_makes[make] += latest
            if latest and body == VAN and generic in PICKUP_MODELS:
                pickup_models[generic] += latest
            if latest and make == "VOLKSWAGEN" and generic in CALIFORNIA_MODELS:
                california_models[generic] += latest
            if historical:
                make = name(make)
                model = name(model)
                generic = name(generic).removeprefix(make + " ")
                if model:
                    exact_variants[(make, model)][body] += historical
                if generic:
                    generic_models[(make, generic)][body] += historical
    match = generic_models
    match.update(exact_variants)
    match = {key: max(counts, key=counts.get) for key, counts in match.items()
             if max(counts.values()) >= 0.99 * counts.total()}
    return totals, car_models, motorcycle_makes, pickup_models, california_models, match


# These named models are documented pickups. Dual-purpose names such as
# Land Rover Defender remain out because they also denote other body shapes.
PICKUP_MODELS = {
    "FIAT FULLBACK", "FORD RANGER", "GWM POER", "ISUZU D-MAX", "ISUZU RODEO",
    "KGM MUSSO", "MAZDA BT-50", "MERCEDES X CLASS", "MITSUBISHI L200", "NISSAN NAVARA",
    "NISSAN NP300", "SSANGYONG MUSSO", "TOYOTA HILUX", "VOLKSWAGEN AMAROK",
}
CALIFORNIA_MODELS = {"VOLKSWAGEN CALIFORNIA", "VOLKSWAGEN GRAND CALIFORNIA"}


def car_shapes(car_models, path):
    with path.open(encoding="utf-8", newline="") as source:
        shapes = {r["generic_model"]: r["typical_shape"] for r in csv.DictReader(source)}
    missing = shapes.keys() - car_models.keys()
    if missing:
        raise ValueError(f"Unknown generic models in the shape mapping: {sorted(missing)}")
    counts = Counter()
    for model, vehicles in car_models.items():
        counts[shapes.get(model, "unmapped")] += vehicles
    return counts


def motor_traffic(path):
    ns = {
        "t": "urn:oasis:names:tc:opendocument:xmlns:table:1.0",
        "o": "urn:oasis:names:tc:opendocument:xmlns:office:1.0",
        "p": "urn:oasis:names:tc:opendocument:xmlns:text:1.0",
    }
    with ZipFile(path) as workbook:
        root = ElementTree.fromstring(workbook.read("content.xml"))
    table = root.find(".//t:table[@t:name='TRA0104']", ns)
    rows = defaultdict(dict)
    year_column = None
    for row in table.findall("t:table-row", ns):
        cells = []
        for cell in row.findall("t:table-cell", ns):
            repeat = int(cell.get(f"{{{ns['t']}}}number-columns-repeated", "1"))
            contents = cell.get(f"{{{ns['o']}}}value") or "".join(
                part.text or "" for part in cell.findall("p:p", ns)
            ).strip()
            cells.extend([contents] * min(repeat, 40))
        if cells and cells[0] == "Road Type":
            year_column = cells.index("2025")
        elif year_column is not None and len(cells) > year_column and cells[5] == "Billion vehicle miles":
            road, management, setting, vehicle = cells[:4]
            rows[" / ".join((road, management, setting))][vehicle] = float(cells[year_column])
    mixes = {}
    for key, series in rows.items():
        total = series.pop("All Motor Vehicles")
        if abs(total - sum(series.values())) > 0.21 or len(series) != 5:
            raise ValueError(f"Unexpected vehicle mileage subtotal for {key}")
        mixes[key] = {
            "total_billion_vehicle_miles": total,
            "class_billion_vehicle_miles": series,
            "weights": proportion(series),
        }
    if len(mixes) != 8:
        raise ValueError(f"Expected eight road classes, found {len(mixes)}")
    return mixes


def heavy_motorhomes(path):
    by_country = Counter()
    by_weight = Counter()
    with path.open(encoding="utf-8-sig", newline="") as source:
        for row in csv.DictReader(source):
            if row["BodyTypeDetailed"] != "Motor Home/Caravan" or row["RoadUsing"] != "1":
                continue
            count = int(row["2025"])
            by_country[row["Geography"]] += count
            if row["Geography"] == "United Kingdom":
                by_weight[row["MaximumGrossWeightBand"]] += count
    if by_country["Great Britain"] + by_country["Northern Ireland"] != by_country["United Kingdom"]:
        raise ValueError("GB and Northern Ireland heavier motorhome counts should sum to the UK")
    if not by_weight or by_weight.total() != by_country["United Kingdom"]:
        raise ValueError("Heavier motorhome counts by weight should sum to the UK")
    return {
        "index_url": STOCK_PAGE,
        "data_url": HEAVY_CSV,
        "sha256": file_sha256(path),
        "period": "2025 Q4",
        "dataset_body_type": "Motor Home/Caravan",
        "coverage": "Licensed road-using vehicles over 3.5 tonnes in df_VEH0520",
        "counts_by_geography": dict(sorted(by_country.items())),
        "uk_counts_by_gross_weight_band": dict(sorted(by_weight.items())),
    }


def mot_colours(path, month, matches):
    colours = defaultdict(Counter)
    age_colours = defaultdict(Counter)
    seen = set()
    bad_rows = 0
    digest = sha256()
    path_handle = sys.stdin.buffer if path == "-" else open(path, "rb")
    with path_handle as source:
        header = source.readline()
        digest.update(header)
        checksum = crc32(header)
        if next(csv.reader([header.decode("utf-8")])) != MOT_FIELDS:
            raise ValueError("Unexpected MOT CSV header")
        for raw_line in source:
            digest.update(raw_line)
            checksum = crc32(raw_line, checksum)
            # The bulk export has a few malformed quotes. Per-line parsing
            # leaves adjacent complete records available for the aggregate.
            try:
                row = next(csv.reader([raw_line.decode("utf-8")], strict=True))
            except csv.Error:
                bad_rows += 1
                continue
            if len(row) != len(MOT_FIELDS):
                bad_rows += 1
                continue
            _, vehicle, test_date, category, test, outcome, _, _, make, model, colour, _, _, first_use, _ = row
            if test_date[:7] != month:
                raise ValueError(f"MOT input contains a test outside {month}")
            if test != "NT" or outcome not in {"P", "F", "PRS"} or not vehicle or vehicle in seen:
                continue
            if category in {"1", "2"}:
                group = "motorcycles"
            elif category == "7":
                group = "class_7_goods_vehicles"
            elif category == "4":
                match = matches.get((name(MAKE_ALIASES.get(make, make)), name(model)))
                group = {CAR: "matched_cars", VAN: "matched_lgvs"}.get(match, "other_or_unmatched_class_4")
            else:
                continue
            seen.add(vehicle)
            colour = colour.strip() or "UNRECORDED"
            colours[group][colour] += 1
            if category == "4":
                colours["all_class_4"][colour] += 1
            if group == "matched_cars" and first_use[:4].isdigit():
                year = first_use[:4]
                age_colours[year][colour] += 1
    by_group = {key: colour_summary(counts) for key, counts in sorted(colours.items())}
    class_4 = colours["all_class_4"].total()
    assigned = sum(colours[group].total() for group in ("matched_cars", "matched_lgvs", "other_or_unmatched_class_4"))
    if not 500_000 < class_4 < 5_000_000 or class_4 != assigned:
        raise ValueError(f"Unexpected number of valid class 4 MOTs for {month}")
    if month in MOT_MONTH_CRC and checksum != MOT_MONTH_CRC[month]:
        raise ValueError(f"MOT input CRC for {month} differs from the source archive")
    return {
        "month": month,
        "csv_sha256": digest.hexdigest(),
        "csv_crc32": f"{checksum:08x}",
        "malformed_rows_skipped": bad_rows,
        "groups": by_group,
        "matched_car_cohorts": {
            year: colour_summary(counts) for year, counts in sorted(age_colours.items())
            if year in {"2005", "2010", "2015", "2019", "2020", "2021", "2022"}
        },
    }


def colour_summary(counts):
    known = counts.copy()
    unknown = known.pop("UNRECORDED", 0)
    known = dict(known.most_common())
    return {
        "vehicles": counts.total(),
        "unrecorded": unknown,
        "colour_counts": known,
        "colour_weights": proportion(known),
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("licensing_csv", type=Path)
    parser.add_argument("traffic_ods", type=Path)
    parser.add_argument("mot_csv", help="An uncompressed monthly DVSA CSV or - for stdin")
    parser.add_argument("mot_month", help="Month of the DVSA extract, formatted YYYY-MM")
    parser.add_argument("output", type=Path)
    parser.add_argument("--heavy-licensing-csv", type=Path, help="Optional DfT df_VEH0520.csv")
    parser.add_argument("--cross-check", nargs=2, metavar=("MOT_CSV", "YYYY-MM"),
                        help="A second DVSA month. Either month's CSV may use stdin")
    args = parser.parse_args()
    if args.mot_csv == "-" and args.cross_check and args.cross_check[0] == "-":
        parser.error("Only one extract may use stdin")
    shape_mapping = Path(__file__).with_name("model-shapes.csv")
    totals, cars, bikes, pickups, california_models, matches = counted_stock(args.licensing_csv)
    shapes = car_shapes(cars, shape_mapping)
    if sum(shapes.values()) != totals[CAR]:
        raise ValueError("Car shape subtotals do not cover the licensed car denominator")
    result = {
        "attribution": "Contains public sector information licensed under the Open Government Licence v3.0.",
        "licence": LICENCE,
        "licensed_stock_uk": {
            "index_url": STOCK_PAGE,
            "data_url": STOCK_CSV,
            "sha256": file_sha256(args.licensing_csv),
            "period": STOCK_PERIOD,
            "licensing_class_counts": dict(totals),
            "top_20_car_models": dict(cars.most_common(20)),
            "top_15_motorcycle_makes": dict(bikes.most_common(15)),
            "car_typical_shape_counts": dict(shapes.most_common()),
            "car_typical_shape_share": proportion(dict(shapes.most_common())),
            "car_shape_mapping_sha256": file_sha256(shape_mapping),
            "lgv_named_pickup_models": dict(pickups.most_common()),
            "volkswagen_california_motorhome_models": dict(california_models.most_common()),
        },
        "road_traffic_gb": {
            "index_url": TRAFFIC_PAGE,
            "data_url": TRAFFIC_ODS,
            "sha256": file_sha256(args.traffic_ods),
            "period": "2025",
            "road_type_mix": motor_traffic(args.traffic_ods),
        },
        "mot_colour_gb": {
            "index_url": MOT_PAGE,
            "archive_url": MOT_ARCHIVE,
            "stock_join_period": MATCH_PERIOD,
            **mot_colours(args.mot_csv, args.mot_month, matches),
        },
    }
    if args.heavy_licensing_csv:
        result["heavy_motorhome_stock_uk"] = heavy_motorhomes(args.heavy_licensing_csv)
    if args.cross_check:
        metric_groups = ("matched_cars", "matched_lgvs", "class_7_goods_vehicles", "motorcycles")
        cross_check = mot_colours(*args.cross_check, matches)
        first_groups = result["mot_colour_gb"]["groups"]
        differences = {}
        for key in metric_groups:
            first_weights = first_groups[key]["colour_weights"]
            check_weights = cross_check["groups"][key]["colour_weights"]
            differences[key] = round(max(
                abs(first_weights.get(colour, 0) - check_weights.get(colour, 0))
                for colour in first_weights.keys() | check_weights.keys()
            ) * 100, 3)
        result["mot_colour_gb"]["cross_check"] = {
            "month": cross_check["month"],
            "csv_sha256": cross_check["csv_sha256"],
            "csv_crc32": cross_check["csv_crc32"],
            "malformed_rows_skipped": cross_check["malformed_rows_skipped"],
            "groups": {
                key: {metric: cross_check["groups"][key][metric]
                      for metric in ("vehicles", "colour_weights")}
                for key in metric_groups
            },
            "largest_difference_percentage_points": differences,
        }
    args.output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
