#!/usr/bin/env python3
"""Query GBIF occurrence totals from openly licensed survey datasets."""

import argparse
from datetime import date
import itertools
import json
from pathlib import Path
import time
from urllib.error import HTTPError, URLError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

SPECIES = (
    ('Red kite', 'Milvus milvus'),
    ('Common buzzard', 'Buteo buteo'),
    ('Common raven', 'Corvus corax'),
    ('Common kestrel', 'Falco tinnunculus'),
    ('Herring gull', 'Larus argentatus'),
    ('Northern gannet', 'Morus bassanus'),
    ('Pink-footed goose', 'Anser brachyrhynchus'),
    ('Brent goose', 'Branta bernicla'),
    ('Common starling', 'Sturnus vulgaris'),
    ('Common woodpigeon', 'Columba palumbus'),
    ('Barn swallow', 'Hirundo rustica'),
    ('Eurasian oystercatcher', 'Haematopus ostralegus'),
)
LON = (-9.5, -5.0, -1.5, 3.3)
LAT = (49.55, 52.00, 54.25, 56.50, 59.95)
WINDOWS = tuple((x0, y0, x1, y1) for (y0,y1),(x0,x1) in itertools.product(zip(LAT,LAT[1:]),zip(LON,LON[1:])))
FILTERS = dict(country='GB', license=('CC0_1_0','CC_BY_4_0'), year='2010,2025', hasCoordinate='true',
               hasGeospatialIssue='false', occurrenceStatus='PRESENT', basisOfRecord='HUMAN_OBSERVATION', limit=0)
BASE = 'https://api.gbif.org/v1/'
DATASETS = (
    '415f27b8-65e5-4cb3-878d-649ac43350d1',  # RSPB Annual Reserve Avian Monitoring, CC0
    'ed11774e-0639-43fb-a5fd-76fe395b9a62',  # Woodland Trust Dartmoor, CC0
    '594e1181-c38a-4f44-b78c-ceab50351cca',  # National Trust Species Records, CC0
    '3470d506-e667-4e3f-b178-819669684c05',  # European Seabirds At Sea, CC BY 4.0
    'efb3f1a0-43d5-4ae6-a58f-4fd61043756a',  # National Trust for Scotland, CC BY 4.0
    '887e6209-ea70-46a7-9652-fc94ca97ae0a',  # Scottish Wildlife Trust, CC BY 4.0
)
LICENSE_URLS = {
    'http://creativecommons.org/publicdomain/zero/1.0/legalcode':'CC0_1_0',
    'http://creativecommons.org/licenses/by/4.0/legalcode':'CC_BY_4_0',
}


def get(path, parameters=None):
    url = BASE+path
    if parameters:
        url += '?' + urlencode(parameters, doseq=True)
    for attempt in range(3):
        try:
            request = Request(url, headers={'User-Agent': 'OpenSkyAtlas/1.0 regional aggregates'})
            with urlopen(request, timeout=35) as response:
                return json.load(response)
        except HTTPError as e:
            if attempt==2 or e.code not in (429, 500, 502, 503, 504):
                raise
            time.sleep(min(15, int(e.headers.get('Retry-After','3'))))
        except URLError:
            if attempt==2:
                raise
            time.sleep(3)


def totals(key, polygon=None, facets=False):
    args = {**FILTERS, 'taxonKey':key, 'datasetKey':DATASETS}
    if polygon is not None:
        w,s,e,n = polygon
        args['geometry'] = f'POLYGON(({w} {s},{e} {s},{e} {n},{w} {n},{w} {s}))'
    if facets:
        args = list(args.items())+[('facet','datasetKey'),('facet','month'),('facet','license'),('facetLimit','1000')]
    result = get('occurrence/search', args)
    if result['results']:
        raise ValueError('GBIF endpoint returned records to a count-only request')
    return result


def collect(path):
    records = []
    inputs = {}
    sources = []
    for key in DATASETS:
        metadata = get('dataset/'+key)
        licence = LICENSE_URLS.get(metadata['license'].replace('https://','http://'))
        if licence not in FILTERS['license']:
            raise ValueError(f'Unexpected source licence for {key}')
        entry = dict(title=metadata['title'], licence=licence, dataset=key,
                     url='https://www.gbif.org/dataset/'+key, doi=metadata['doi'])
        if metadata.get('citation',{}).get('text'):
            entry['citation']=metadata['citation']['text']
        sources.append(entry)
    for label, name in SPECIES:
        matched = get('species/match', dict(name=name, kingdom='Animalia', strict='true'))
        if matched['matchType']!='EXACT' or matched.get('canonicalName')!=name:
            raise ValueError(f'No exact GBIF name for {name}')
        key = matched['usageKey']
        summary = totals(key, facets=True)
        facets = {f['field']: {r['name']:r['count'] for r in f['counts']} for f in summary['facets']}
        if (summary['count']<12 or not set(facets['LICENSE'])<=set(FILTERS['license'])
                or not set(facets['DATASET_KEY'])<=set(DATASETS)
                or sum(facets['LICENSE'].values())!=summary['count']):
            raise ValueError(f'No well-licensed GBIF summary for {name}')
        counts = []
        for box in WINDOWS:
            time.sleep(.42)
            counts.append(totals(key, box)['count'])
        months = [facets['MONTH'].get(str(i),0) for i in range(1,13)]
        for dataset, n in facets['DATASET_KEY'].items():
            inputs.setdefault(dataset, {})[name] = n
        records.append(dict(common=label, scientific=name, taxon=int(key), national=summary['count'],
                            regions=counts, months=months))
        print(f'{label}: {summary["count"]:,} national open-licensed records counted as aggregates', flush=True)
    for entry in sources:
        entry['counts']=inputs.get(entry['dataset'],{})
    result = dict(queried=str(date.today()), licences=FILTERS['license'], source='GBIF Occurrence API',
                  filter=FILTERS, windows=WINDOWS, species=records, datasets=sources)
    tmp=path.with_suffix('.partial.json')
    tmp.write_text(json.dumps(result,indent=2,sort_keys=True)+'\n')
    tmp.replace(path)
    print(f'{len(sources)} open-licensed datasets, {len(records)} species, {len(WINDOWS)} regions')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output',type=Path)
    collect(parser.parse_args().output)
