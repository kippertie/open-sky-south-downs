#!/usr/bin/env python3
"""Build deterministic reference cohorts directly from published DfT CSV columns."""

import argparse
from collections import Counter, defaultdict
import csv
from datetime import date
import hashlib
import io
import json
from pathlib import Path
import re
from zipfile import ZipFile


def archive(folder, kind):
    return folder/f'dft_traffic_counts_{kind}.zip'


def rows(path):
    with ZipFile(path) as compressed:
        with compressed.open(compressed.namelist()[0]) as stream:
            yield from (r for r in csv.DictReader(io.TextIOWrapper(stream, encoding='utf-8-sig')) if r['year']=='2025')


def vehicles(row):
    def number(s):
        return int(row[s] or 0)
    return [number('all_motor_vehicles'),number('cars_and_taxis'),number('LGVs'),
            sum(number(k) for k in ('HGVs_2_rigid_axle','HGVs_3_rigid_axle','HGVs_4_or_more_rigid_axle')),
            sum(number(k) for k in ('HGVs_3_or_4_articulated_axle','HGVs_5_articulated_axle','HGVs_6_articulated_axle')),
            number('buses_and_coaches'),number('two_wheeled_motor_vehicles')]


def stable(site):
    return hashlib.blake2s(('roads-2025-audit-v1:'+str(site)).encode(),digest_size=8).digest()


def name_code(name):
    pattern=re.search(r'([MABC])\s?(\d+)\s*(\(M\))?',name.upper())
    if not pattern:return 0
    kind,n,motorway=pattern.groups()
    return 10000*('MABC'.index(kind)+1 if motorway is None else 1)+min(9999,int(n))


def inside(x,y,gap=0):
    x,y=x-502000,y-108000
    return -42000-gap<=x<=66000+gap and -16000-gap<=y<=44400+gap and (x<=-13200+gap or y<=24000+gap)


def aadf(path):
    sites={}
    for row in rows(path):
        if not row['easting'] or not row['northing']:continue
        x,y=int(row['easting']),int(row['northing'])
        v=vehicles(row)
        if not v[0] or not (64000<=x<712000 and 0<=y<1016000):continue
        site=int(row['count_point_id'])
        road=row['road_name'].strip()
        classification=row['road_category']
        road_code=name_code(road)
        kind='M' if classification.endswith('M') else 'A' if classification.endswith('A') else 'B' if road_code//10000==3 else 'Minor'
        if kind in ('B','Minor') and v[0]<=1000:bucket='Quiet minor'
        elif kind=='M' and v[0]>=110000:bucket='Busy M'
        elif kind=='A' and v[0]<=3500:bucket='Quiet A'
        else:bucket=kind
        sites[site]=dict(site=site,x=x,y=y,road=road,code=road_code,kind=kind,
                         classCode=classification,bucket=bucket,region=row['region_name'],
                         council=row['local_authority_name'],quality=row['estimation_method'],
                         method=row['estimation_method_detailed'],daily=v,
                         ends=[row['start_junction_road_name'],row['end_junction_road_name']],
                         pilot=inside(x,y),boundary=inside(x,y,1400) and not inside(x,y,-1400))
    return sites


def assemble_pool(folder,output):
    daily=aadf(archive(folder,'aadf'))
    strata=defaultdict(list)
    for row in daily.values():strata[row['bucket'],row['region'],row['quality']].append(row)
    chosen={}
    for key,cohort in sorted(strata.items()):
        order=sorted(cohort,key=lambda r:stable(r['site']))
        # Draw independently of approach geometry or simulated flow.
        for row in order[:14]:chosen[row['site']]=row
    historic=[r for r in daily.values() if r['pilot'] or r['boundary']]
    for row in historic:chosen[row['site']]=row
    for key,k,order in (('M',25,lambda a:-a['daily'][0]),
                        ('B',14,lambda a:a['daily'][0]),
                        ('Minor',27,lambda a:a['daily'][0])):
        for row in sorted((r for r in daily.values() if r['kind']==key),key=order)[:k]:
            chosen[row['site']]=row
            row['stress']=True
    chosen=sorted(chosen.values(),key=lambda r:r['site'])
    (output/'pool.json').write_text(json.dumps(dict(population=len(daily),points=chosen),separators=(',',':'))+'\n')
    (output/'pool.in').write_text(''.join(f"{r['site']} {r['x']} {r['y']}\n" for r in chosen))
    print('Published count points',len(daily),'initial deterministic pool',len(chosen))


def observed(folder,output):
    stations={x['site']:x for x in json.loads((output/'sites.json').read_text())['sites']}
    readings=defaultdict(dict)
    for row in rows(archive(folder,'raw_counts')):
        site=int(row['count_point_id'])
        if site not in stations:continue
        hour=int(row['hour'])
        if not 7<=hour<19:continue
        key=site,row['count_date']
        readings[key][row['direction_of_travel'],hour]=vehicles(row)
    usable=defaultdict(list)
    rejected=Counter()
    for (site,day),record in sorted(readings.items()):
        directions=sorted({d for d,hour in record})
        complete=all((d,i) in record for d in directions for i in range(7,19))
        position=stations[site]
        if not complete or not directions or len(directions)>2:
            rejected[site]+=1
            continue
        count=[[sum(record[d,h][j] for d in directions) for j in range(7)] for h in range(7,19)]
        share=sum(a[0] for a in count)/position['daily'][0]
        used_in_source_profile=.2<share<1.6 and sum(a[0]>0 for a in count)>=4
        # Keep the directly observed directional tally. Alignment with the
        # model direction is only evaluated when headings are meaningful.
        direction=[dict(code=d,counts=[record[d,h] for h in range(7,19)]) for d in directions]
        usable[site].append(dict(date=day,complete=True,estimatedInputToPooledClock=used_in_source_profile,
                                 dayShare=share,counts=count,directions=direction))
    cases=[]
    comparison=[]
    for site,o in stations.items():
        for t in (date(2025,1,21),date(2025,7,16),date(2025,10,14)):
            ordinal=t.timetuple().tm_yday
            cases.append((site,ordinal,'profile'))
        for candidate in usable.get(site,[]):
            d=date.fromisoformat(candidate['date'])
            ordinal=d.timetuple().tm_yday
            cases.append((site,ordinal,'observed'))
            comparison.append(dict(site=site,ordinal=ordinal,**candidate))
    (output/'cases.in').write_text(''.join(f'{i} {d} {k}\n' for i,d,k in sorted(set(cases))))
    (output/'observed.json').write_text(json.dumps(dict(observed=comparison,rejectedPartial=dict(rejected)),separators=(',',':'))+'\n')
    print('Complete measured site-days',len(comparison),'on',len({o['site'] for o in comparison}),'matched sites. Retained hour bands 07–19.')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('mode',choices=('pool','observed'))
    p.add_argument('source',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    (assemble_pool if args.mode=='pool' else observed)(args.source,args.output)
