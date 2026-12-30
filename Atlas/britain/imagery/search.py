"""Query a compact, cloud-screened Earth Search scene list."""
import sys,json,subprocess,urllib.parse as url,concurrent.futures as cf
from pathlib import Path
out=Path(sys.argv[1])
out.mkdir(exist_ok=True,parents=True)
def collect(y):
    file=out/f'{y}.json'
    if file.exists():return
    params={'collections':'sentinel-2-l2a','bbox':sys.argv[2] if len(sys.argv)>2 else '-7.0,49.89,1.83,58.7','limit':200,
        'datetime':f'{y}-04-21T00:00:00Z/{y}-09-25T23:59:00Z',
        'query':json.dumps({'eo:cloud_cover':{'lt':8.5}}),'fields':'id,bbox,properties.eo:cloud_cover,properties.s2:nodata_pixel_percentage,properties.datetime,-assets,-links,-geometry'}
    page='https://earth-search.aws.element84.com/v1/search?'+url.urlencode(params)
    items=[]
    for i in range(8):
        raw=subprocess.check_output(['curl','--retry','3','--max-time','100','-fsSL',page])
        body=json.loads(raw)
        print(y,'matched',body.get('numberMatched'),len(raw),'bytes',flush=True)
        for f in body['features']:
            p=f['properties']
            items.append([f['id'],f.get('bbox'),p['eo:cloud_cover'],p.get('s2:nodata_pixel_percentage',0)])
        page=next(('https://earth-search.aws.element84.com/v1/search?'+url.urlencode({**params,'next':url.parse_qs(url.urlsplit(l['href']).query)['next'][0]}) for l in body['links'] if l['rel']=='next'),None)
        if not page:break
    file.write_text(json.dumps(items))
with cf.ThreadPoolExecutor(3) as ex:list(ex.map(collect,[2025,2024,2026,2023]))
