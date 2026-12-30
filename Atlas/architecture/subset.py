"""Export or replay the measured subset without the regional source rasters."""
import argparse,gzip,hashlib,json,tempfile
from pathlib import Path
from types import SimpleNamespace
from landmarks import IDS
from build import pack

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()
def export(a):
    d=json.loads(a.candidates.read_text())
    clouds={f.stem:json.loads(f.read_text()) for f in sorted(a.measurements.glob('*.json'))}
    ids={uid for rows in clouds.values() for uid in rows}
    ids.update(IDS.values());ids.update(('w1162821758','w131189024'))
    ids.update(uid for uid,(k,*_) in d.items() if k=='cooling')
    if len(clouds)<1623 and not a.partial:raise ValueError('Incomplete regional survey')
    # Include the observation and joins for rejected peaks too. They are
    # needed to reproduce overlap handling and filtering deterministically.
    subset={uid:d[uid] for uid in sorted(ids)}
    records={'version':1,'structures_sha256':digest(a.structures),'region':json.loads(a.region.read_text()),
             'observations':clouds,'candidates':subset}
    tmp=a.file.with_suffix('.part')
    raw=json.dumps(records,sort_keys=True,ensure_ascii=False,separators=(',',':')).encode()
    tmp.write_bytes(gzip.compress(raw,compresslevel=9,mtime=0))
    tmp.replace(a.file)
    print('Exported',len(subset),'features across',len(clouds),'survey tiles')
def replay(a):
    d=json.loads(gzip.decompress(a.file.read_bytes()))
    if d.get('version')!=1:raise ValueError('Unsupported survey subset')
    if d['structures_sha256']!=digest(a.structures):raise ValueError('Use the matching XC Structures.bin')
    with tempfile.TemporaryDirectory() as temp:
        root=Path(temp);rows=root/'survey';rows.mkdir()
        for stem,observations in d['observations'].items():
            if len(stem.split('_'))!=2 or not all(q.isdigit() for q in stem.split('_')):raise ValueError('Invalid survey coordinate')
            (rows/(stem+'.json')).write_text(json.dumps(observations))
        region=root/'region.json';region.write_text(json.dumps(d['region']))
        candidates=root/'catalogue.json';candidates.write_text(json.dumps(d['candidates']))
        pack(SimpleNamespace(candidates=candidates,measurements=rows,region=region,
                             structures=a.structures,dest=a.dest,report=a.report))
def main():
    p=argparse.ArgumentParser(description=__doc__)
    q=p.add_subparsers(dest='cmd',required=True)
    a=q.add_parser('export')
    for key in ('candidates','measurements','region','structures','file'):a.add_argument(key,type=Path)
    a.add_argument('--partial',action='store_true')
    b=q.add_parser('replay')
    for key in ('file','structures','dest','report'):b.add_argument(key,type=Path)
    args=p.parse_args()
    (export if args.cmd=='export' else replay)(args)
if __name__=='__main__':main()
