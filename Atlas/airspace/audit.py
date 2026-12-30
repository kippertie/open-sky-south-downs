"""Reject historical charts and known private airspace or flight evidence.
File names and known file digests are a backstop to a release allowlist.
"""
import hashlib,sys,zipfile
from pathlib import Path
event='03902a619e0cb9a2fe01579a2aba37ad1e3e7ee81f20b0ee861feef7370e3eeb'
rural='1726854d867a065c9c6e73121174fab542fa8c4bbe49784768f749640464ecad'
def check(path):
    packed=path.is_file()
    checked=0
    def inspect(name,n,read):
        nonlocal checked
        checked+=1
        key=name.lower()
        if any(k in key for k in ('eg_aip_ds','uk-aip.zip','volumes.tsv','/airspace-fixtures/','/sightline/','openair3-','events-2026.geojson')):raise ValueError('Private chart material '+name)
        if key.endswith(('airspace.yaml','airspace.geojson','.aixm','.aip','.openair','.igc')):
            raise ValueError('Unexpected data file '+name)
        if n not in (38846,385913) and not key.endswith('.skychart'):return
        binary=read()
        digest=hashlib.sha256(binary).hexdigest()
        if digest in (rural,event) or key.endswith('.skychart'):raise ValueError('Unexpected chart '+name)
    if packed:
        with zipfile.ZipFile(path) as z:
            if len(set(z.namelist()))!=len(z.namelist()):raise ValueError('Duplicate filenames')
            for f in z.infolist():
                inspect(f.filename,f.file_size,lambda:z.read(f))
    else:
        for p in path.rglob('*'):
            if p.is_symlink():raise ValueError('Unexpected link '+str(p))
            if p.is_file():inspect(str(p.relative_to(path)),p.stat().st_size,p.read_bytes)
    if not checked:raise ValueError('Empty release')
    print('Verified',path.name,checked,'files with no known chart or flight data')
if __name__=='__main__':
    if len(sys.argv)<2:raise SystemExit('Supply the app, release archive, updater or source kit.')
    for path in sys.argv[1:]:check(Path(path))
