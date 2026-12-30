"""Read the published June census tables and boundary crosswalks."""

from dataclasses import dataclass
import json
from pathlib import Path
from urllib.request import urlopen
from shutil import copyfileobj
from xml.etree import ElementTree
from zipfile import ZipFile

import numpy as np
from pyogrio.raw import read

SPECIES = ('sheep', 'cattle', 'beef_cows', 'dairy_cows')
COUNTRIES = {'E': 'England', 'S': 'Scotland', 'W': 'Wales'}
TABLE = '{urn:oasis:names:tc:opendocument:xmlns:table:1.0}'
OFFICE = '{urn:oasis:names:tc:opendocument:xmlns:office:1.0}'
TEXT = '{urn:oasis:names:tc:opendocument:xmlns:text:1.0}'

ENGLISH_REGIONS = {
    'North East (England)': 'North East',
    'North West (England)': 'North West and Merseyside',
    'Yorkshire and The Humber': 'Yorkshire and The Humber',
    'East Midlands (England)': 'East Midlands',
    'West Midlands (England)': 'West Midlands',
    'East (England)': 'Eastern',
    'London': 'South East (incl. London)',
    'South East (England)': 'South East (incl. London)',
    'South West (England)': 'South West',
}


@dataclass(frozen=True)
class Zone:
    code: str
    name: str
    geometry: dict


def download(raw):
    sources = json.loads(Path(__file__).with_name('sources.json').read_text())
    raw.mkdir(parents=True, exist_ok=True)
    for name, url in sources.items():
        path = raw / name
        if path.is_file():
            continue
        tmp = path.with_suffix('.part')
        print(f'Downloading {name}', flush=True)
        with urlopen(url, timeout=45) as source, tmp.open('wb') as output:
            copyfileobj(source, output)
        tmp.replace(path)


def ods_rows(path, sheet, width):
    # Some workbooks have a million repeated blank rows. Read only populated
    # rows and retain logical column indices without expanding empty tails.
    with ZipFile(path) as archive, archive.open('content.xml') as xml:
        in_sheet = False
        for event, node in ElementTree.iterparse(xml, events=('start', 'end')):
            if node.tag == TABLE + 'table':
                if event == 'start':
                    in_sheet = node.get(TABLE + 'name') == sheet
                elif in_sheet:
                    return
            elif node.tag == TABLE + 'table-row' and event == 'end':
                if in_sheet:
                    row = [''] * width
                    col = 0
                    for cell in node:
                        repeat = int(cell.get(TABLE + 'number-columns-repeated', 1))
                        if col >= width:
                            break
                        value = cell.get(OFFICE + 'value')
                        if value is None:
                            value = ' '.join(''.join(p.itertext()) for p in cell.iter(TEXT + 'p'))
                        row[col:col + min(repeat, width - col)] = [value.strip()] * min(
                            repeat, width - col)
                        col += repeat
                    if any(row):
                        yield row
                node.clear()
    raise ValueError(f'Missing sheet {sheet} in {path.name}')


def gdal_rows(path, sheet):
    # The Scottish XLSX and Welsh ODS workbooks retain their original columns.
    _, _, _, columns = read(path, layer=sheet)
    return list(zip(*columns))


def counts(row, columns):
    return np.array([float(row[i]) if i is not None and row[i] not in
                     (None, '', 'c', '#', 'X', '[c]', '-') else np.nan for i in columns])


def lookup(raw):
    features = json.loads((raw / 'lad.geojson').read_text())['features']
    zones = []
    for feature in features:
        props = feature['properties']
        code = props['LAD25CD']
        if code[0] in COUNTRIES:
            zones.append(Zone(code, props['LAD25NM'], feature['geometry']))
    zones.sort(key=lambda z: z.code)
    features = json.loads((raw / 'itl-lad.json').read_text())['features']
    england_itl = {}
    for feature in features:
        attrs = feature['attributes']
        if attrs['LAD25CD'].startswith('E'):
            england_itl[attrs['LAD25CD']] = (ENGLISH_REGIONS[attrs['ITL125NM']], attrs['ITL325NM'])
    assert set(england_itl) == {z.code for z in zones if z.code.startswith('E')}
    assert [sum(z.code.startswith(c) for z in zones) for c in COUNTRIES] == [296, 32, 22]
    return zones, england_itl


def national(raw):
    values = np.zeros((3, 4), dtype=np.int64)
    names = list(COUNTRIES.values())
    for sheet, rows_to_species in (
            ('Cattle_by_country', {'Total cattle and calves': 1, 'Beef herd': 2, 'Dairy herd': 3}),
            ('Sheep_by_country', {'Total sheep & lambs': 0})):
        rows = list(ods_rows(raw / 'uk-june.ods', sheet, 180))
        year_col = rows[2].index('2025')
        columns = range(year_col - 2, year_col + 1)
        assert [rows[3][i] for i in columns] == names
        rows = {row[0]: row for row in rows}
        for row, species in rows_to_species.items():
            values[:, species] = np.rint(counts(rows[row], columns))
    return dict(zip(COUNTRIES, values))


def england(raw, zones, hierarchy):
    authority_names = {z.name for z in zones if z.code.startswith('E')}
    county_names = {county for _, county in hierarchy.values()}
    region_names = {region for region, _ in hierarchy.values()}
    local = {r[0]: counts(r, (10, 9, None, None))
             for r in ods_rows(raw / 'eng-local.ods', '2025', 11) if r[0] in authority_names}
    county = {r[0]: counts(r, (91, 81, 72, 71))
              for r in ods_rows(raw / 'eng-county.ods', '2025', 92)
              if r[0] in county_names | region_names}
    assert set(local) == authority_names
    assert set(county) == county_names | region_names
    assert all(np.isfinite(county[name]).all() for name in region_names)
    return local, county


def scotland(raw, zones):
    names = {z.name for z in zones if z.code.startswith('S')}
    local = {}
    for row in gdal_rows(raw / 'sco-local.xlsx', 'Table_2')[6:38]:
        name = row[0].replace(' & ', ' and ')
        local[name] = counts(row, (10, 9, None, None))
    parish = {int(r[2]): counts(r, (7, 5, 3, 4))
              for r in gdal_rows(raw / 'sco-parish.xlsx', 'Table_1') if str(r[2]).isdigit()}
    assert set(local) == names
    assert len(parish) == 891
    return local, parish


def wales(raw, zones):
    names = {z.name for z in zones if z.code.startswith('W')}
    file = raw / 'wal-small.ods'
    rows = gdal_rows(file, 'Lookup')
    authorities = {r[0]: (r[1], r[2]) for r in rows[18:40]}
    areas = {str(r[0]): r[2] for r in rows[44:] if str(r[0]).isdigit()}
    canonical = {name.casefold(): name for name in names}
    canonical['rhondda cynon taff'] = 'Rhondda Cynon Taf'
    stat_columns = (24, 36, 38, 37)
    local_values = {key: [] for key in authorities}
    for row in gdal_rows(file, 'SmallAreas'):
        if str(row[0]) == '2020' and str(row[2]) in areas:
            local_values[areas[str(row[2])]].append(counts(row, stat_columns))
    assert len(areas) == 235
    assert sum(len(rows) for rows in local_values.values()) == len(areas)
    local = {}
    hierarchy = {}
    for key, (region, name) in authorities.items():
        name = canonical[name.casefold()]
        published = np.array(local_values[key])
        summed = np.nansum(published, axis=0)
        local[name] = np.where(np.isfinite(published).any(axis=0), summed, np.nan)
        hierarchy[name] = region
    regions = {r[4]: counts(r, stat_columns) for r in gdal_rows(file, 'Regions')
               if str(r[0]) == '2020' and r[4] in hierarchy.values()}
    assert set(local) == names
    assert len(regions) == 7
    return local, hierarchy, regions
