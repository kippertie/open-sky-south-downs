"""Export a new, separate manifest from the current OS Download API catalogue."""
import argparse
import json
from pathlib import Path
import re
import requests


def export(terrain,openmap):
    dem=[x for x in terrain if x['fileName']=='terr50_gagg_gb.zip']
    sheets=[x for x in openmap if re.fullmatch('opmplc_essh_[a-z]{2}[.]zip',x['fileName']) and x['area']!='GB']
    if len(dem)!=1 or len(sheets)<45 or len(set(x['area'] for x in sheets))!=len(sheets):
        raise ValueError('Product distribution changed. Inspect OS catalogues.')
    for item in dem+sheets:
        if not item['url'].startswith('https://api.os.uk/downloads/v1/products/'):
            raise ValueError('Check the source URL')
    return {'terrain':dem[0],'sheets':sheets}


def request(product):
    r=requests.get(f'https://api.os.uk/downloads/v1/products/{product}/downloads',timeout=45)
    r.raise_for_status()
    return r.json()


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    a=p.parse_args()
    if a.output.exists():raise FileExistsError(a.output)
    m=export(request('Terrain50'),request('OpenMapLocal'))
    a.output.write_text(json.dumps(m,ensure_ascii=False,indent=2)+'\n')
