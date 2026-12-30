"""Assemble and index OS OpenMap Local GB and Geofabrik. Previous cached inputs are read only."""
from pathlib import Path
import zipfile,os,shutil,sys,json,hashlib,requests,time,subprocess,concurrent.futures
from datetime import datetime,timezone
def fetch(p,url):
    meta=p.with_name(p.name+'.meta')
    if p.exists() and meta.exists():return
    for i in range(5):
        try:
            m=requests.get(url+'.md5',timeout=45);m.raise_for_status()
            expected=m.text.split()[0]
            tmp=p.with_suffix('.part');h=hashlib.md5()
            with requests.get(url,timeout=(15,100),stream=True) as r,tmp.open('wb') as f:
                r.raise_for_status()
                for chunk in r.iter_content(1024**2):f.write(chunk);h.update(chunk)
            if h.hexdigest()!=expected:raise ValueError('changed, retry')
            tmp.replace(p)
            meta.write_text(json.dumps(dict(url=url,md5=expected,modified=r.headers.get('Last-Modified'),size=p.stat().st_size)))
            print(p.name,p.stat().st_size,flush=True);return
        except (OSError,ValueError,requests.RequestException) as e:
            print(p.name,i,repr(e),flush=True);time.sleep((i+1)*30)
    raise RuntimeError(p.name)
def unpack(p,d):
    with zipfile.ZipFile(p) as z:
        for item in z.namelist():
            name=Path(item).name
            if not name.startswith(p.stem[-2:].upper()+'_'):continue
            if Path(name).suffix not in ['.dbf','.prj','.shx','.shp','.cpg']:continue
            f=d/name
            if f.is_file() and f.stat().st_size==z.getinfo(item).file_size:continue
            if f.is_symlink():raise IOError(f)
            with z.open(item) as src,f.open('wb') as dst:shutil.copyfileobj(src,dst)
def run(base,cache,layers,geo):
    cache.mkdir(exist_ok=True,parents=True)
    for f in sorted((base/'vector').iterdir()):
        q=cache/f.name
        if not q.exists() and f.is_file():q.symlink_to(f)
    for z in sorted((base/'Britain/terrain').glob('opmplc*.zip')):
        unpack(z,cache)
    jobs=[((cache/(v['properties']['id']+'.osm.pbf')),v['properties']['urls']['pbf']) for v in json.load(open(geo))['features'] if v['properties'].get('parent')=='england'or v['properties']['id'] in ('wales','scotland')]
    def index(name):
        return subprocess.run([sys.executable,'-u','vector/index.py',cache,layers,name],check=True)
    def osm(job):
        path,href=job
        if not path.exists():fetch(path,href)
        index(path.name.split('.')[0])
    sheets=sorted(set(f.name.split('_')[0] for f in cache.glob('*_*.shp')))
    print('OS',sheets,'OSM',len(jobs),flush=True)
    jobs.sort(key=lambda j:(j[0].exists(),j[0].name not in ('wales.osm.pbf','scotland.osm.pbf'),j[0].name))
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        tasks=[pool.submit(index,'fields')]+[pool.submit(osm,j) for j in jobs[:2]]+[pool.submit(index,s) for s in sheets]+[pool.submit(osm,j) for j in jobs[2:]]
        for t in tasks:t.result()
    print('Indexed',len(tasks),flush=True)
if __name__=='__main__':run(*map(Path,sys.argv[1:]))
