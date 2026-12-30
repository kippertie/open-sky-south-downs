"""Construct a separated revision tree, leaving all current renders intact.

Run under the original XC_CACHE. Once prepared the revision has its own
XC_CACHE, XC_PREVIOUS_SURVEYS, ATLAS_PACK and ATLAS_LIBFIELD. Inputs with
no changes are read through links. All new files are written by atomic
replacement in private output directories, never to the baseline.
"""
from .terrain import SRC,HOME,BACK,full,write,name,stamp,scot_key,intersects
import sys,os,json,argparse,struct
from pathlib import Path
from collections import defaultdict,Counter
ROOT=SRC.parent
EXT=ROOT/'extension'
UPDATE=ROOT/'update'
NEW=UPDATE/'cache'
def link(dst,source):
    assert not dst.parent.is_symlink() and source.exists(),(dst,source)
    if dst.is_symlink():
        assert dst.readlink()==source,(dst,source)
        return
    if dst.exists():return
    dst.symlink_to(source)
def overlay(dst,base,suffix):
    dst.mkdir(exist_ok=True,parents=True)
    assert not dst.is_symlink() and base.is_dir()
    for f in base.iterdir():
        if f.suffix in suffix and not f.name.startswith('.'):link(dst/f.name,f)
def init():
    assert SRC.is_absolute() and (EXT/'phase5.geojson').is_file()
    NEW.mkdir(exist_ok=True,parents=True)
    assert not UPDATE.is_symlink() and not NEW.is_symlink()
    link(NEW/'ceh',EXT/'ceh')
    for folder in ('agriculture','bake','clubs','defences','elevation','height','landuse','monuments',
            'power','priority','rural','satellite','sites','towns','turf','vector','wales','launch.json'):
        link(NEW/folder,SRC/folder)
    (NEW/'roofs').mkdir(exist_ok=True)
    for f in (SRC/'roofs').iterdir():
        if f.name not in ('stats','annotations') and not f.name.startswith('.'):link(NEW/'roofs'/f.name,f)
    (NEW/'roofs/annotations').mkdir(exist_ok=True)
    for f in (SRC/'roofs/annotations').iterdir():
        if f.name!='pack' and not f.name.startswith('.'):link(NEW/'roofs/annotations'/f.name,f)
    for stage,ext in [('native/pack','.json'),('metrics/verify_pack','.npz'),('roofs/stats/pack','.json'),
                      ('roofs/annotations/pack','.json')]:
        overlay(NEW/stage,SRC/stage,{ext})
    (NEW/'metrics/revision').mkdir(exist_ok=True)
    for stage,ext in [('Ridges',('.fine','.bin')),('Houses',('.roof','.beds','.tint','.bin'))]:
        overlay(UPDATE/'pack'/stage,ROOT/'pack'/stage,ext)
    for stage in ('XC','Atlas','Environs','Finished','Connections','Monuments'):
        if stage=='Finished' and (UPDATE/'pack/Finished.base').is_symlink():
            assert (UPDATE/'pack/Finished').is_dir() and not (UPDATE/'pack/Finished').is_symlink()
            continue
        link(UPDATE/'pack'/stage,ROOT/'pack'/stage)
    link(UPDATE/'tmp',ROOT/'tmp')
    scotland=NEW/'scotland'
    scotland.mkdir(exist_ok=True)
    for asset in ('base-survey.json','overview','mountain','inventory.csv'):
        link(scotland/asset,SRC/'scotland'/asset)
    overlayNative(SRC/'scotland',json.loads((SRC/'scotland/footprints.json').read_bytes()))
    files=scotland/'footprints.json'
    if not files.exists():write(files,(SRC/'scotland/footprints.json').read_bytes())
    stamp('revision ready',NEW)
def overlayNative(folder,inventory):
    for r in inventory:
        path=Path(r['path'])
        if path.parts[0]=='overview':continue
        assert path.parts[0]=='native' and '..' not in path.parts
        dst=NEW/'scotland'/path
        dst.parent.mkdir(exist_ok=True,parents=True)
        link(dst,folder/path)
        if (folder/path).with_suffix('.json').exists():link(dst.with_suffix('.json'),(folder/path).with_suffix('.json'))
def scotland(stage="extended"):
    sys.path.insert(0,str(HOME/'atlas/scotland'))
    from audit import header_issues
    src=SRC/'scotland'
    assert stage in ('extended','approaches','final')
    batch=src/stage
    selected=(batch/'paired.txt').read_text().split()
    incoming=json.loads((batch/'footprints.json').read_bytes())
    if set(selected)!={r['key']for r in incoming} or len(selected)!=len(incoming):
        raise ValueError(f'Scottish pairs still being collected. {len(incoming)} / {len(selected)}')
    assert len(set(selected))==len(selected)
    pairs=defaultdict(list)
    old=json.loads((src/'footprints.json').read_bytes())
    if stage in ('approaches','final'):
        first=json.loads((src/'extended/footprints.json').read_bytes())
        assert (NEW/'metrics/revision/scotland.list').is_file()
        assert {r['key']for r in first}==set((src/'extended/paired.txt').read_text().split())
        old.extend(first)
        if stage=='final':
            second=json.loads((src/'approaches/footprints.json').read_bytes())
            assert (NEW/'metrics/revision/approaches.list').is_file()
            assert {r['key']for r in second}==set((src/'approaches/paired.txt').read_text().split())
            old.extend(second)
    elif (NEW/'metrics/revision/approaches.list').exists():
        raise RuntimeError('approaches already included in the survey inventory')
    current=json.loads((NEW/'scotland/footprints.json').read_bytes())
    assert current==old or current==old+incoming,'unexpected prior survey inventory'
    paths={q['path']for q in old}
    for r in incoming:
        assert r['metre']<1.0001 and r['path'].startswith('native/')
        assert r['path'] not in paths
        pairs[scot_key(r)].append(r['kind'])
    assert all(sorted(v)==['dsm','dtm']for v in pairs.values())
    err=header_issues(batch,incoming)
    assert not err,err[:3]
    overlayNative(batch,incoming)
    records=old+incoming
    assert len(set(r['path']for r in records))==len(records)
    # Add native pairs without replacing the 4 m base inventory. The
    # loader chooses the finest valid file in each dataset and band.
    write(NEW/'scotland/footprints.json',json.dumps(records,separators=(',',':')).encode())
    bounds=[r['bounds']for r in incoming]
    touched=sorted(name(x,y) for x,y in full if any(intersects((x-350,y-350,x+12350,y+12350),b) for b in bounds))
    report={'extended':'scotland.list','approaches':'approaches.list','final':'extra-scotland.list'}[stage]
    if stage=='final':
        reserved=set((NEW/'metrics/revision/future-scotland.txt').read_text().split())
        assert set(touched)<=reserved
    write(NEW/'metrics/revision'/report,('\n'.join(touched)+'\n').encode())
    stamp('validated Scotland',len(incoming),'files',len(pairs),'pairs',len(touched),'blocks')
def approaches():
    scotland('approaches')
def complete_scotland():
    scotland('final')
def photos():
    paths=list((ROOT/'pack/Surface').glob('*.pan'))
    assert len(paths)==len(full)
    assert (ROOT/'pack/Surface/Index.bin').stat().st_size==16+12*len(paths)
    overlay(UPDATE/'pack/Surface',ROOT/'pack/Surface',{'.bin','.pan','.tide','.fell'})
    overlay(NEW/'surface/pack',SRC/'surface/pack',{'.json'})
    stamp('base flight imagery is available for revision')
def main():
    p=argparse.ArgumentParser()
    p.add_argument('stage',choices=['init','scotland','approaches','complete_scotland','photos'])
    a=p.parse_args()
    assert SRC.name=='cache' and (SRC.parent/'extension/ceh').is_dir()
    globals()[a.stage]()
if __name__=='__main__':main()

