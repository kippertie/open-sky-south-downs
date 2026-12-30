"""Independently verify the serialized Great Britain livestock grid."""

import argparse
import csv
from decimal import Decimal
import hashlib
import json
from pathlib import Path

SPECIES = ('sheep', 'cattle', 'beef_cows', 'dairy_cows')
CONTROL = (28_664_222, 7_644_594, 1_075_979, 1_518_786)


def verify(root):
    metadata = json.loads((root / 'validation.json').read_text())
    grid = root / 'gb_livestock_6km.tsv'
    assert hashlib.sha256(grid.read_bytes()).hexdigest() == metadata['data_sha256']
    assert metadata['survey_reference_date'] == '2025-06-01'
    assert metadata['crs'] == 'EPSG:27700'
    assert metadata['lattice_origin_m'] == [64000, -4200]
    assert metadata['cell_m'] == 6000
    assert metadata['sample_m'] == 600
    observed = {}
    all_land = Decimal('0')
    all_grazable = Decimal('0')
    with grid.open(newline='') as source:
        rows = csv.DictReader(source, delimiter='\t')
        assert rows.fieldnames == ['easting', 'northing', *SPECIES, 'land_km2', 'grazable_km2']
        previous = None
        for row in rows:
            easting = int(row['easting'])
            northing = int(row['northing'])
            assert (easting - 64000) % 6000 == (northing + 4200) % 6000 == 0
            assert previous is None or previous < (northing, easting)
            previous = (northing, easting)
            population = tuple(int(row[name]) for name in SPECIES)
            assert min(population) >= 0
            assert sum(population[2:]) <= population[1]
            land = Decimal(row['land_km2'])
            grazing = Decimal(row['grazable_km2'])
            assert 0 <= grazing <= land <= 36 and land > 0
            assert land % Decimal('.36') == grazing % Decimal('.36') == 0
            observed[(easting, northing)] = population
            all_land += land
            all_grazable += grazing
    assert len(observed) == metadata['land_cells']
    assert 7250 < len(observed) < 7350
    assert 226_000 < all_land < 230_000
    assert 115_000 < all_grazable < 128_000
    totals = tuple(sum(column) for column in zip(*observed.values()))
    assert totals == CONTROL == tuple(metadata['gb_totals'][name] for name in SPECIES)
    assert totals == tuple(sum(nation[name] for nation in metadata['country_totals'].values())
                           for name in SPECIES)

    # Broad land-use and geography regressions. These are grid corners.
    brecon, cheshire = observed[(298000, 217800)], observed[(358000, 355800)]
    norfolk, london = observed[(622000, 319800)], observed[(526000, 175800)]
    shetland, cairngorms = observed[(442000, 1159800)], observed[(298000, 799800)]
    assert brecon[0] > 5 * brecon[1] and brecon[0] > norfolk[0] * 10
    assert cheshire[3] > 500 and cheshire[3] > 10 * cheshire[2]
    assert london[0] < 50 and london[1] < 50
    assert shetland[0] > 500 and shetland[3] < 25
    assert cairngorms[1] < 300
    assert (402000, 667800) not in observed  # North Sea
    print(f'Validated {len(observed):,} cells and all four June 2025 GB livestock totals')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', nargs='?', type=Path, default=Path(__file__).parent)
    verify(parser.parse_args().directory)
