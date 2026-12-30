"""Merge national place names into an existing regional Open Sky gazetteer.

Run python3 places.py GB.zip Data/Places.tsv Data/Britain/Places.tsv
using https://download.geonames.org/export/dump/GB.zip and pyproj.
The output preserves each original GeoNames ID and the regional entries.
It is a filtered, re-ordered derivative of GeoNames, CC BY 4.0.
The December 2026 source archive SHA-256 used here was
e3bb5a0b658b49c01d72706a7dceb01ce36d2befd034d5b15959979f494024f0.
"""
import argparse
from collections import Counter
import csv
from io import TextIOWrapper
from pathlib import Path
import sys
from zipfile import ZipFile

import pyproj
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'sky'/'Tools'))
from XCProjection import PIPELINE


CREDIT=('# GeoNames · GB selection and regional merge · https://www.geonames.org/ · '
        'CC BY 4.0 · https://creativecommons.org/licenses/by/4.0/')
FEATURES=set('HLL HLLS RK RKS RDGE CAPE CLF PT MT MTS PASS ISL ISLS LK BAY FJD GRGE VAL '
             'RSV CSTL ANS HSTS OBPT BDG LTHSE PAL RUIN MSTY'.split())


def entries(archive,previous):
    project=pyproj.Transformer.from_pipeline(PIPELINE)
    old={}
    for line in previous.read_text(encoding='utf8').splitlines():
        if not line or line.startswith('#'):continue
        pop,name,lat,lon,feature,gid=line.split('\t')
        old[gid]=(int(pop),name,lat,lon,feature,gid)
    with ZipFile(archive) as z, z.open('GB.txt') as raw:
        for r in csv.reader(TextIOWrapper(raw,encoding='utf8'),delimiter='\t',quoting=csv.QUOTE_NONE):
            gid,name,lat,lon,feature,pop=r[0],r[1],r[4],r[5],r[7],int(r[14])
            if gid in old or gid=='2648147' or r[10]=='NIR':continue  # no national centroid
            town=r[6]=='P' and feature.startswith('PPL') and (feature!='PPLX' or pop>0)
            if not town and feature not in FEATURES:continue
            if not name.isprintable() or not name or len(name.encode())>=96 or len(gid)>8:continue
            e,n=project.transform(float(lon),float(lat),direction='INVERSE')
            if not (64000<=e<700000 and 0<=n<1000000):continue
            old[gid]=(pop,name,lat,lon,feature,gid)
    return sorted(old.values(),key=lambda item:(-item[0],item[1],item[-1]))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('archive',type=Path)
    p.add_argument('regional',type=Path)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    if a.output.resolve()==a.regional.resolve():raise ValueError('Supply a different output path')
    rows=entries(a.archive,a.regional)
    counts=Counter(row[4] for row in rows)
    missing={'London','Glasgow','Edinburgh','Isle of Wight','The Needles','Ben Nevis',
             'Lasham','Cardiff','Scafell Pike','Cairn Gorm'}-{row[1] for row in rows}
    if missing:raise ValueError(f'Missing expected place names {missing}')
    a.output.parent.mkdir(parents=True,exist_ok=True)
    temp=a.output.with_suffix('.part')
    with temp.open('w',encoding='utf8',newline='') as out:
        print(CREDIT,file=out)
        for row in rows:print(*row,sep='\t',file=out)
    temp.replace(a.output)
    print(len(rows),'locations',dict(counts))


if __name__=='__main__':
    main()
