#!/usr/bin/env python3
"""Collect only broad aggregate counts for additional British species."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import date
import importlib.util
import json
from pathlib import Path
import time

from catalogue import SENSITIVE, SPECIES

spec=importlib.util.spec_from_file_location('legacy_observations',Path(__file__).resolve().parents[1]/'observations.py')
source=importlib.util.module_from_spec(spec)
spec.loader.exec_module(source)
PUBLISHER_DATASETS=('20995a7c-8956-4974-b1e9-251d1270a8ea',)


def licences():
    verified={}
    for key in source.DATASETS+PUBLISHER_DATASETS:
        row=source.get('dataset/'+key)
        code=source.LICENSE_URLS.get(row['license'].replace('https://','http://'))
        if code not in source.FILTERS['license']:
            if key in PUBLISHER_DATASETS:
                print(f'Skipped {row["title"]!r} (licence outside CC0 or CC BY 4.0)',flush=True)
                continue
            raise ValueError(f'Changed licence for {key}')
        verified[key]=dict(title=row['title'],licence=code,dataset=key,
                           url='https://www.gbif.org/dataset/'+key,doi=row['doi'])
        if row.get('citation',{}).get('text'):verified[key]['citation']=row['citation']['text']
    source.DATASETS=tuple(verified)
    return verified


def probe(bird):
    taxon=source.get('species/match',dict(name=bird.scientific,kingdom='Animalia',strict='true'))
    canonical=taxon.get('canonicalName','')
    if taxon.get('matchType')!='EXACT' or (canonical!=bird.scientific and bird.enum not in ('Grouse','Jackdaw')):
        raise ValueError(f'Unexpected GBIF taxonomy for {bird.scientific}: {canonical}')
    key=taxon['usageKey']
    national=source.totals(key,facets=True)
    facets={f['field']:{v['name']:v['count'] for v in f['counts']} for f in national['facets']}
    licensed=facets['LICENSE']
    counts=facets['DATASET_KEY']
    if not set(licensed)<=set(source.FILTERS['license']) or not set(counts)<=set(source.DATASETS) or sum(licensed.values())!=national['count']:
        raise ValueError(f'Unverified licences for {bird.scientific}')
    regions=[]
    if bird.enum=='Grouse' and national['count']<20:
        # The original upland distribution comes from broad published
        # ecological facts when only a small subspecies sample is indexed.
        print(f'{bird.name} has sparse exact-name evidence. Original moorland habitat model retained.',flush=True)
    for box in source.WINDOWS:
        time.sleep(.38)
        number=source.totals(key,box)['count']
        # Each region is hundreds of kilometres across. Suppress small
        # counts before writing, with a higher threshold for sensitive birds.
        threshold=18 if bird.enum in SENSITIVE else 8
        regions.append(int(number) if number>=threshold else 0)
    months=[facets['MONTH'].get(str(i),0) for i in range(1,13)]
    months=[int(n) if n>=(12 if bird.enum in SENSITIVE else 4) else 0 for n in months]
    print(f'{bird.name}: {national["count"]:,} national records in aggregate sources',flush=True)
    return dict(id=bird.enum,common=bird.name,scientific=bird.scientific,canonical=canonical,taxon=key,
                national=national['count'],regions=regions,months=months,datasets=counts)


def collect(path):
    valid=licences()
    with ThreadPoolExecutor(max_workers=2) as pool:
        species=list(pool.map(probe,SPECIES))
    data=dict(source='GBIF Occurrence API',queried=str(date.today()),windows=source.WINDOWS,
              filter=source.FILTERS,species=species,datasets=list(valid.values()))
    tmp=path.with_suffix('.partial.json')
    tmp.write_text(json.dumps(data,indent=2,sort_keys=True)+'\n')
    tmp.replace(path)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    collect(p.parse_args().output)
