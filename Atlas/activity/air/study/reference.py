#!/usr/bin/env python3
"""Extract the 2025 DfT annual commercial movements reference (thousands)."""
import argparse
import json
from pathlib import Path
from xml.etree import ElementTree as ET
from zipfile import ZipFile

CODE = {
    'heathrow':'EGLL','gatwick':'EGKK','manchester':'EGCC','stansted':'EGSS','edinburgh':'EGPH',
    'luton':'EGGW','birmingham':'EGBB','glasgow':'EGPF','bristol':'EGGD','belfast international':'EGAA',
    'newcastle':'EGNT','liverpool (john lennon)':'EGGP','leeds bradford':'EGNM','london city':'EGLC',
    'east midlands international':'EGNX','southampton':'EGHI','aberdeen':'EGPD','inverness':'EGPE',
    'exeter':'EGTE','bournemouth':'EGHH','cardiff wales':'EGFF','southend':'EGMC','belfast city (george best)':'EGAC',
    'farnborough':'EGLF','newquay':'EGHQ','teesside international airport':'EGNV','norwich':'EGSH','prestwick':'EGPK',
    'kirkwall':'EGPA','stornoway':'EGPO','wick john o groats':'EGPC','sumburgh':'EGPB',
    'biggin hill':'EGKB','blackpool':'EGNH','dundee':'EGPN','humberside':'EGNJ','shoreham':'EGKA',
    'gloucestershire':'EGBJ','cambridge':'EGSC','oxford (kidlington)':'EGTK','hawarden':'EGNR',
    "isles of scilly (st mary's)":'EGHE','lands end (st just)':'EGHC','lydd':'EGMD',
}
ODS_SOURCE='https://assets.publishing.service.gov.uk/media/6b2019e906c5a490a9c730a1/avi0102.ods'
NS={'t':'urn:oasis:names:tc:opendocument:xmlns:table:1.0','text':'urn:oasis:names:tc:opendocument:xmlns:text:1.0'}


def movements(path):
    with ZipFile(path) as archive:
        root=ET.fromstring(archive.read('content.xml'))
    out={}
    for tab in root.findall('.//t:table',NS):
        name=tab.get('{'+NS['t']+'}name')
        if name not in ('AVI0102b','AVI0102c'):continue
        column=None
        for row in tab.findall('t:table-row',NS):
            cells=[]
            for cell in row.findall('t:table-cell',NS):
                n=int(cell.get('{'+NS['t']+'}number-columns-repeated','1'))
                cells.extend([''.join(cell.itertext()).strip()]*min(n,16))
            if '2025' in cells and 'Reporting Airport' in cells[0]:
                column=cells.index('2025')
                continue
            if column is None or len(cells)<=column:continue
            code=CODE.get(cells[0].partition(' [Note ')[0].casefold())
            if code is None:continue
            try:number=float(cells[column].replace(',',''))
            except ValueError:continue
            out[code]=dict(name=cells[0], annualBothDirectionsThousands=number,
                           referencePerDirectionPerDay=round(1000*number/(2*365),2),sheet=name)
    if len(out)<20 or out.get('EGLL',{}).get('annualBothDirectionsThousands')!=478.:
        raise ValueError('Check DfT table release, units or airport mapping')
    return out


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('input',type=Path)
    p.add_argument('output',type=Path)
    args=p.parse_args()
    args.output.write_text(json.dumps(dict(release='AVI0102, 17 December 2026',year=2025,
                                          source=ODS_SOURCE,reference=movements(args.input)),indent=2,sort_keys=True)+'\n')
