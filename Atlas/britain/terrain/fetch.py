"""Fetch or verify OS OpenData archives for the national preview."""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import re
import time
import zipfile

import requests

HERE = Path(__file__).resolve().parent
MANIFEST = HERE/'editions.json'


def matches(path, info):
    if not path.is_file() or path.stat().st_size != info['size']:
        return False
    h = hashlib.md5(usedforsecurity=False)
    with path.open('rb') as f:
        for block in iter(lambda:f.read(1<<20), b''):
            h.update(block)
    return h.hexdigest() == info['md5']


def lookup(output, previous, name):
    if previous and (previous/name).is_file() and not (output/name).exists():
        return previous/name
    return output/name


def obtain(item, output, previous, offline=False):
    name = item['fileName']
    if not re.fullmatch('opmplc_essh_[a-z]{2}[.]zip|terr50_gagg_gb[.]zip',name):
        raise ValueError(name)
    existing = lookup(output,previous,name)
    if matches(existing,item):
        print('verified',name,flush=True)
        return False
    if offline:
        raise IOError(f'Missing or changed archive {name}')
    dest=output/name
    tmp=output/(name+'.part')
    if dest.exists():
        raise IOError(f'Unverified existing file {dest}, use a fresh cache')
    for trial in range(4):
        try:
            with requests.get(item['url'],stream=True,timeout=(25,90)) as req:
                req.raise_for_status()
                with tmp.open('wb') as out:
                    for data in req.iter_content(1024*512):
                        out.write(data)
                        if out.tell()>item['size']:
                            raise ValueError('Archive larger than published size')
            if not matches(tmp,item):
                raise ValueError('OS catalogue size or MD5 differs. Check edition.')
            with zipfile.ZipFile(tmp) as z:
                if z.testzip() is not None:
                    raise IOError('Zip CRC check failed')
            tmp.replace(dest)
            print('downloaded',name,item['size'],flush=True)
            return True
        except (requests.RequestException,OSError,zipfile.BadZipFile) as err:
            print('retry',name,str(err)[:180],flush=True)
            if trial==3: raise
            time.sleep(7*(trial+1))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('output',type=Path)
    p.add_argument('--previous',type=Path, help='also reuse verified files from a read-only cache')
    p.add_argument('--offline',action='store_true',help='verify all files without network access')
    p.add_argument('--only',choices=['terrain','sheets'])
    p.add_argument('--manifest',type=Path,default=MANIFEST)
    args=p.parse_args()
    if not args.offline:args.output.mkdir(exist_ok=True,parents=True)
    index=json.loads(args.manifest.read_bytes())
    files=[] if args.only=='terrain' else index['sheets']
    if args.only!='sheets':files=[index['terrain']]+files
    with concurrent.futures.ThreadPoolExecutor(3) as pool:
        jobs=[pool.submit(obtain,k,args.output,args.previous,args.offline) for k in files]
        count=sum(j.result() for j in concurrent.futures.as_completed(jobs))
    print(len(files),'verified archives including',count,'new downloads')


if __name__=='__main__':
    main()
