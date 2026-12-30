"""Refresh the base maps or verify a frozen copy of the original downloads."""
import os,sys,subprocess,json,hashlib,requests
from pathlib import Path
here=Path(__file__).resolve().parent
s=json.loads((here/'sources.json').read_bytes())
source=Path(os.environ.get('XC_INPUTS',here.parent/'cache'))/'vector'
source.mkdir(parents=True,exist_ok=True)
if '--verify' not in sys.argv:
    subprocess.run([sys.executable,here/'download.py',source,','.join(s['sheets']),','.join(s['extracts'])],check=True)
    for name in ('GB.zip','ukfields.parquet'):
        path=source/name
        if path.exists():continue
        tmp=path.with_suffix('.part')
        with requests.get(s['files'][name]['url'],stream=True,timeout=(30,90)) as r:
            r.raise_for_status()
            with tmp.open('wb') as out:
                for b in r.iter_content(2**20):out.write(b)
        if name=='ukfields.parquet':
            with tmp.open('rb') as f:assert hashlib.file_digest(f,'md5').hexdigest()==s['files'][name]['md5']
        else:
            from zipfile import ZipFile
            with ZipFile(tmp) as z:assert 'GB.txt' in z.namelist() and not z.testzip()
        tmp.replace(path)
mismatch=[]
for name,entry in s['files'].items():
    path=source/name
    if not path.exists():mismatch.append(name);continue
    with path.open('rb') as f:
        if hashlib.file_digest(f,'md5').hexdigest()!=entry['md5']:mismatch.append(name)
if mismatch:
    print('Versions differ from this build:',', '.join(mismatch))
    if '--verify' in sys.argv:raise SystemExit(1)
else:print('All',len(s['files']),'base map downloads match this build.')
if '--index' in sys.argv:
    subprocess.run([sys.executable,here/'index.py',source,here.parent/'layers',*s['sheets'],'fields','all'],check=True)
    if not (here.parent/'layers/tidal').exists():subprocess.run([sys.executable,here/'tides.py',source],check=True)
