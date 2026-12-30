"""Download OS OpenMap Local, OS Terrain 50 and OSM extracts without overwriting validated inputs."""
from pathlib import Path
import concurrent.futures as cf,shutil,sys,time,requests,hashlib,json,zipfile
cache=Path(sys.argv[1])
here=Path(__file__).resolve().parent
cache.mkdir(parents=True,exist_ok=True)
def catalogue(name,url):
    path=here/(name+'.json')
    if not path.exists():
        r=requests.get(url,timeout=60);r.raise_for_status();path.write_bytes(r.content)
    return json.loads(path.read_bytes())
osmap=catalogue('os','https://api.os.uk/downloads/v1/products/OpenMapLocal/downloads')
terr=catalogue('terr','https://api.os.uk/downloads/v1/products/Terrain50/downloads')
geo=catalogue('geofabrik','https://download.geofabrik.de/index-v1-nogeom.json')
squares=sys.argv[2].split(',')
counties=sys.argv[3].split(',')
links={f['properties']['id']:f['properties']['urls']['pbf'] for f in geo['features'] if f['properties'].get('parent')=='england' or f['properties']['id']=='wales'}
jobs=[(f['fileName'],f['url'],f['md5']) for f in osmap+terr if f['area'] in squares and 'Shapefile' in f['format'] or f['format'].startswith('ASCII Grid')]
jobs.sort(key=lambda j:'su.zip' not in j[0])
jobs.extend([(k+'.osm.pbf',links[k],None) for k in counties if k])
def get(job):
    name,url,expected=job
    file=cache/name
    if file.exists() and (cache/(name+'.meta')).exists():return
    for n in range(5):
        try:
            tmp=cache/(name+'.part')
            if not expected:
                m=requests.get(url+'.md5',timeout=30)
                if m.ok: expected=m.text.strip().split()[0]
            h=hashlib.md5()
            with requests.get(url,stream=True,timeout=(30,90)) as r:
                r.raise_for_status()
                with tmp.open('wb') as f:
                    for chunk in r.iter_content(1024*512):h.update(chunk);f.write(chunk)
            if expected and h.hexdigest()!=expected:raise RuntimeError((h.hexdigest(),expected))
            if tmp.stat().st_size<1e5:raise ValueError(tmp.stat().st_size)
            if name.startswith('opmplc'):
                with zipfile.ZipFile(tmp) as z:
                    for item in z.namelist():
                        if Path(item).stem.split('_')[-1] in ['Woodland','Building','Glasshouse','Area','Line','RailwayTrack','Foreshore','TidalWater','OrnamentalStructure','Road','Roundabout','RailwayStation','Carriageway','MotorwayJunction','NamedPlace','RoadTunnel','RoadBridge']:
                            with z.open(item) as src,(cache/Path(item).name).open('wb') as dst:shutil.copyfileobj(src,dst)
            tmp.replace(file)
            (cache/(name+'.meta')).write_text(json.dumps(dict(url=url,md5=h.hexdigest(),modified=r.headers.get('Last-Modified'),size=file.stat().st_size)))
            print(name,file.stat().st_size,flush=True)
            return
        except Exception as e:
            print('retry',n,name,str(e)[:160],flush=True);time.sleep(4*(n+1))
    raise RuntimeError(name)
with cf.ThreadPoolExecutor(3) as pool:list(pool.map(get,jobs))
