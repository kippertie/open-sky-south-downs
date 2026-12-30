"""Build and validate atlas livestock headcount estimates on 6 km BNG cells."""

import argparse
from collections import defaultdict
import csv
import hashlib
import json
from pathlib import Path

import numpy as np

import inputs
import mesh

COLUMNS = ('easting', 'northing', *inputs.SPECIES, 'land_km2', 'grazable_km2')


def shares(observed, support, prior_share=0.0):
    """Blend disclosed observations with habitat support, without recovering suppressions."""
    prior = support / support.sum()
    missing = ~np.isfinite(observed)
    data = np.where(missing, 0, observed)
    if data.sum() == 0:
        return prior
    if missing.any():
        prior_share = max(prior_share, min(0.35, 0.09 + 0.60 * prior[missing].sum()))
    return (1 - prior_share) * data / data.sum() + prior_share * prior


class Allocation:
    def __init__(self, grid, zones):
        self.grid = grid
        self.zones = zones
        self.rows = [np.flatnonzero(grid.authority == i) for i in range(len(zones))]
        self.available = np.array([grid.habitat[rows].sum(axis=0) for rows in self.rows])
        self.values = np.zeros_like(grid.habitat)

    def add(self, authority, species, count):
        rows = self.rows[authority]
        self.values[rows, species] += count * self.grid.habitat[rows, species] / self.available[authority, species]

    def eng(self, raw, hierarchy, controls):
        local, published = inputs.england(raw, self.zones, hierarchy)
        geography = defaultdict(lambda: defaultdict(list))
        for i, zone in enumerate(self.zones):
            if zone.code in hierarchy:
                region, county = hierarchy[zone.code]
                geography[region][county].append(i)
        for species, total in enumerate(controls):
            denominator = sum(published[name][species] for name in geography)
            for region, counties in geography.items():
                region_count = total * published[region][species] / denominator
                county_support = np.array([self.available[ids, species].sum() for ids in counties.values()])
                county_counts = np.array([published[name][species] for name in counties])
                county_values = region_count * shares(county_counts, county_support)
                for count, ids in zip(county_values, counties.values()):
                    if count == 0:
                        continue
                    support = self.available[ids, species]
                    local_species = min(1, species)
                    observed = np.array([local[self.zones[i].name][local_species] for i in ids])
                    if species > 1:
                        # English district cattle herds inform both types. Their
                        # habitat mix helps assign the county's breeding cows.
                        observed *= np.sqrt(support / self.available[ids, 1])
                    for i, value in zip(ids, count * shares(observed, support)):
                        self.add(i, species, value)
        return len(geography), sum(map(len, geography.values()))

    def sco(self, raw, controls):
        local, published = inputs.scotland(raw, self.zones)
        assert set(self.grid.parish_codes) == set(published)
        ids = [i for i, z in enumerate(self.zones) if z.code.startswith('S')]
        parish_codes = self.grid.parish
        parish_support = np.zeros((parish_codes.max() + 1, 4))
        np.add.at(parish_support, parish_codes, self.grid.habitat)
        for species, total in enumerate(controls):
            support = self.available[ids, species]
            splits = []
            parish_totals = []
            for i in ids:
                rows = self.rows[i]
                parishes, inverse = np.unique(parish_codes[rows], return_inverse=True)
                row_support = self.grid.habitat[rows, species]
                split_support = np.bincount(inverse, weights=row_support)
                observed = np.array([published[p][species] if p else np.nan for p in parishes])
                # Shared parishes contribute their proportional support to each council.
                observed *= split_support / parish_support[parishes, species]
                parish_totals.append(np.nansum(observed) if np.isfinite(observed).any() else np.nan)
                parish_weights = shares(observed, split_support, 0.045)
                splits.append(parish_weights[inverse] * row_support / split_support[inverse])
            if species < 2:
                observed = np.array([local[self.zones[i].name][species] for i in ids])
                council_weights = shares(observed, support)
            else:
                council_weights = shares(np.array(parish_totals), support, 0.10)
            for i, weight, distribution in zip(ids, council_weights, splits):
                self.values[self.rows[i], species] = total * weight * distribution
        return len(published)

    def wal(self, raw, controls):
        local, hierarchy, published = inputs.wales(raw, self.zones)
        geography = defaultdict(list)
        for i, zone in enumerate(self.zones):
            if zone.code.startswith('W'):
                geography[hierarchy[zone.name]].append(i)
        for species, total in enumerate(controls):
            denominator = sum(published[name][species] for name in geography)
            for region, ids in geography.items():
                region_count = total * published[region][species] / denominator
                observed = np.array([local[self.zones[i].name][species] for i in ids])
                support = self.available[ids, species]
                # Dairy has 77 undisclosed small-area counts. The region keeps
                # its published share and council splits use mixed evidence.
                prior_share = 0.14 if species == 3 else 0.025
                for i, value in zip(ids, region_count * shares(observed, support, prior_share)):
                    self.add(i, species, value)
        return len(geography)

    def country(self, code):
        rows = np.array([z.code.startswith(code) for z in self.zones])[self.grid.authority]
        tile_count = len(self.grid.coordinates)
        return np.column_stack([np.bincount(self.grid.tile[rows], weights=v[rows], minlength=tile_count)
                                for v in self.values.T])


def rounded(values, target):
    values = np.maximum(values, 0)
    integers = np.floor(values).astype(np.int64)
    extra = int(target - integers.sum())
    if not 0 <= extra <= len(values):
        raise ValueError(f'Cannot round {values.sum()} to {target}')
    winners = np.argsort(-(values - integers), kind='stable')[:extra]
    integers[winners] += 1
    assert integers.sum() == target
    return integers


def fit_cattle(values, targets):
    # Fit within each country's cattle headcount totals while keeping each
    # cell's two breeding herds inside its all-cattle estimate.
    active = values[:, 1] > 0
    cattle = values[active, 1]
    herd = values[active, 2:].copy()
    herd *= np.minimum(1, 0.98 * cattle / np.maximum(herd.sum(axis=1), 1e-30))[:, None]
    candidates = np.column_stack((herd, cattle - herd.sum(axis=1)))
    candidates += cattle[:, None] * 1e-6
    totals = np.r_[targets[2:], targets[1] - targets[2:].sum()]
    for _ in range(300):
        candidates *= (totals / candidates.sum(axis=0))[None, :]
        candidates *= (cattle / candidates.sum(axis=1))[:, None]
        if np.max(np.abs(candidates.sum(axis=0) - totals)) < 2e-6:
            break
    else:
        raise ValueError('National cattle fit failed to converge')
    result = np.zeros_like(values, dtype=np.int64)
    components = np.column_stack([rounded(column, target) for column, target in zip(candidates.T, totals)])
    result[active, 1] = components.sum(axis=1)
    result[active, 2:] = components[:, :2]
    result[:, 0] = rounded(values[:, 0], targets[0])
    assert np.array_equal(result.sum(axis=0), targets)
    return result


def elevation_summary(totals, areas):
    land, _, upland, assessed = areas.T
    full = (land >= 18) & (assessed >= land * 0.9)
    output = {}
    bands = {'predominantly_below_250m': full & (upland < land * 0.1),
             'predominantly_above_250m': full & (upland >= land * 0.5)}
    for band, rows in bands.items():
        if not np.any(rows):
            continue
        density = totals[rows] / land[rows, None]
        stats = np.percentile(density, [25, 50, 75], axis=0).T
        output[band] = dict(cells=int(rows.sum()), density_q25_median_q75_per_land_km2={
            key: list(values) for key, values in zip(inputs.SPECIES, stats.round(1))})
    return output


def sha256(path):
    with path.open('rb') as src:
        return hashlib.file_digest(src, 'sha256').hexdigest()


def write(raw, output, crome, terrain):
    zones, itl = inputs.lookup(raw)
    targets = inputs.national(raw)
    print(f'Read official national controls and {len(zones)} districts', flush=True)
    grid = mesh.build(raw, zones, crome, terrain)
    allocation = Allocation(grid, zones)
    scales = {
        'England': allocation.eng(raw, itl, targets['E']),
        'Scotland': allocation.sco(raw, targets['S']),
        'Wales': allocation.wal(raw, targets['W']),
    }
    print(f'Processed all UK survey geographies {scales}', flush=True)
    by_country = []
    for iso in inputs.COUNTRIES:
        values = allocation.country(iso)
        assert np.allclose(values.sum(axis=0), targets[iso], atol=1e-5, rtol=0)
        by_country.append(fit_cattle(values, targets[iso]))
    totals = np.sum(by_country, axis=0)
    land = np.column_stack([np.bincount(grid.tile, weights=v, minlength=len(totals))
                            for v in grid.measurements.T])
    occupied = land[:, 0] > 0
    assert np.all(totals[~occupied] == 0)
    output.mkdir(exist_ok=True, parents=True)
    data = output / 'gb_livestock_6km.tsv'
    tmp = data.with_suffix('.part')
    with tmp.open('w', newline='') as f:
        writer = csv.writer(f, delimiter='\t', lineterminator='\n')
        writer.writerow(COLUMNS)
        for coord, count, area in zip(grid.coordinates[occupied], totals[occupied], land[occupied]):
            writer.writerow((*coord, *count, f'{area[0]:.2f}', f'{area[1]:.2f}'))
    tmp.replace(data)
    validation = {
        'survey_reference_date': '2025-06-01', 'crs': mesh.CRS,
        'lattice_origin_m': mesh.ORIGIN.tolist(), 'cell_m': mesh.CELL, 'sample_m': mesh.SAMPLE,
        'land_cells': int(occupied.sum()), 'land_km2': round(float(land[:, 0].sum()), 1),
        'grazable_km2': round(float(land[:, 1].sum()), 1),
        'gb_totals': dict(zip(inputs.SPECIES, totals.sum(axis=0).tolist())),
        'country_totals': {inputs.COUNTRIES[iso]: dict(zip(inputs.SPECIES, target.tolist()))
                           for iso, target in targets.items()},
        'survey_geographies': {
            'gb_districts': len(zones), 'english_regions': scales['England'][0],
            'english_itl3_county_units': scales['England'][1], 'scottish_parishes': scales['Scotland'],
            'welsh_agricultural_regions': scales['Wales'], 'welsh_small_areas': 235,
        },
        'scottish_land_samples_outside_agricultural_parish': grid.source_mismatch,
        'crome_2024_used': crome is not None, 'terrain_diagnostic_only': terrain is not None,
        'elevation_diagnostic': elevation_summary(totals, land),
        'sources_sha256': {name: sha256(raw / name)
                           for name in json.loads(Path(__file__).with_name('sources.json').read_text())},
        'data_sha256': sha256(data),
    }
    if crome is not None:
        validation['sources_sha256']['Crops.tif'] = sha256(crome)
    (output / 'validation.json').write_text(json.dumps(validation, indent=2) + '\n')
    print(f'Wrote {data} with {occupied.sum():,} cells', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('raw', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--download', action='store_true', help='Fetch missing public input files')
    parser.add_argument('--crome', type=Path, help='Atlas CROME 2024 Crops.tif for additional England habitat')
    parser.add_argument('--terrain', type=Path, help='South-first OS Terrain 50 NumPy array for diagnostic only')
    args = parser.parse_args()
    if args.download:
        inputs.download(args.raw)
    write(args.raw, args.output, args.crome, args.terrain)


if __name__ == '__main__':
    main()
