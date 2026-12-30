#!/usr/bin/env python3
"""Check the national day and night shape against DfT automatic counters."""

import argparse
from collections import Counter, defaultdict
import csv
from datetime import date, timedelta
import json
from pathlib import Path
import re
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import numpy as np

TABLE='{urn:oasis:names:tc:opendocument:xmlns:table:1.0}'
TYPES=('All motors','Cars and Taxis','Light Commercial Vehicles','Heavy Goods Vehicles')
FIELDS=(('visible',),('car','estate','suv','police'),('van',),('rigid','artic'))


def parse(path,table_name):
    with ZipFile(path) as z:
        book=ET.fromstring(z.read('content.xml'))
    use=next(t for t in book.findall('.//'+TABLE+'table') if t.get(TABLE+'name')==table_name)
    out=defaultdict(dict)
    col=4 if table_name=='TRA0307' else 5
    for line in use.findall(TABLE+'table-row'):
        row=[]
        for element in line.findall(TABLE+'table-cell'):
            row.extend([''.join(element.itertext()).strip()]*min(15,int(element.get(TABLE+'number-columns-repeated','1'))))
            if len(row)>=col+7:break
        if not row or row[0]!='2025' or len(row)<=col+6:continue
        if not re.match(r'^\d\d:00 to \d\d:00$',row[1]):continue
        hour=int(row[1][:2])
        kind=TYPES[0] if table_name=='TRA0307' else row[2]
        if kind not in TYPES:raise ValueError(f'Unexpected vehicle classification {kind!r}')
        out[kind][hour]=[float(x) for x in row[col:col+7]]
    return {k:np.asarray([v[i] for i in range(24)]) for k,v in out.items()}


def norm(a):
    return a/a.sum()


def describe(values):
    return dict(hourPercent=np.round(values*100,3).tolist(),between07and19=round(100*values[7:19].sum(),3),
                overnight00to06=round(100*values[:6].sum(),3),evening19to24=round(100*values[19:].sum(),3),
                peakHour=int(np.argmax(values)),am07to10=round(100*values[7:10].sum(),3))


def main(output):
    public=parse(output/'tra0307.ods','TRA0307')|parse(output/'tra0308.ods','TRA0308')
    site=json.loads((output/'daily.json').read_bytes())
    selected={r['site'] for r in site if r['sample']=='main' and r['strict']}
    actual=defaultdict(lambda:np.zeros((4,24)))
    with (output/'sampled.csv').open() as file:
        for row in csv.DictReader(file):
            station=int(row['site'])
            if station not in selected or row['purpose']!='profile':continue
            for i,fields in enumerate(FIELDS):
                actual[station][i,int(row['hour'])]+=sum(int(row[k]) for k in fields)
    counts=Counter((date(2025,1,1)+timedelta(days=d)).weekday() for d in range(365))
    days=np.asarray([counts[i] for i in range(7)])
    report={}
    for i,name in enumerate(TYPES):
        reference=public[name]
        model=np.mean([norm(a[i,:]) for a in actual.values() if a[i,:].sum()>=15],axis=0)
        weekday=norm(reference[:,:5]@days[:5])
        weekend=norm(reference[:,5:]@days[5:])
        all_days=norm(reference@days)
        report[name]=dict(officialWeekdays=describe(weekday),officialWeekends=describe(weekend),
                          officialAllDays=describe(all_days),modeledEqualSiteMean=describe(model),
                          weekdayShapeDifferencePoints=round(50*np.abs(weekday-model).sum(),3),
                          weekendShapeDifferencePoints=round(50*np.abs(weekend-model).sum(),3),
                          contributingSites=sum(bool(a[i,:].sum()>=15) for a in actual.values()))
    (output/'counter-clock.json').write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    for k,v in report.items():
        print(k,'DfT / Atlas 00–06:',v['officialWeekdays']['overnight00to06'],v['modeledEqualSiteMean']['overnight00to06'],
              '07–19:',v['officialWeekdays']['between07and19'],v['modeledEqualSiteMean']['between07and19'],
              'weekday/weekend profile distance:',v['weekdayShapeDifferencePoints'],v['weekendShapeDifferencePoints'])


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    main(p.parse_args().output)
