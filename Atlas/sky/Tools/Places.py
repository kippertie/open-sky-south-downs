#!/usr/bin/env python3
"""Reduce the GeoNames GB export to named places and relief near the scenery.
Run python3 Tools/Places.py GB.zip Data/Places.tsv. No network required.
The flight planner converts WGS84 to local metres and checks exact bounds.
"""
import csv
import io
import zipfile
import sys

def extract(path):
    with zipfile.ZipFile(path) as z, z.open('GB.txt') as raw:
        rows=csv.reader(io.TextIOWrapper(raw, encoding='utf-8'),delimiter='\t',quoting=csv.QUOTE_NONE)
        for r in rows:
            name,lat,lon,feature,code,pop=r[1],float(r[4]),float(r[5]),r[6],r[7],int(r[14])
            if not (50.1<=lat<=54.1 and -4.8<=lon<=2.1):
                continue
            if not (feature=='P' and code.startswith('PPL') or code in ('HLL','HLLS','RDGE','CAPE','CLF','PT')):
                continue
            if name.isprintable() and len(name.encode())<96:
                yield (pop,name,lat,lon,code,r[0])
if __name__=='__main__':
    places=sorted(extract(sys.argv[1]),key=lambda p:(-p[0],p[1],p[-1]))
    if len(sys.argv)>3:
        import json,pyproj
        blocks=set(map(tuple,json.load(open(sys.argv[3]))))
        project=pyproj.Transformer.from_crs(4326,27700,always_xy=True)
        def inside(p):
            x,y=project.transform(p[3],p[2])
            return (460000+int((x-460000)//12000)*12000,91800+int((y-91800)//12000)*12000) in blocks
        places=[p for p in places if inside(p)]
    with open(sys.argv[2],'w',encoding='utf-8') as out:
        print('# GeoNames · GB subset · https://www.geonames.org/ · CC BY 4.0 · https://creativecommons.org/licenses/by/4.0/',file=out)
        for row in places:
            print(*row,sep='\t',file=out)
    print(len(places),'regional place names before boundary clipping')
