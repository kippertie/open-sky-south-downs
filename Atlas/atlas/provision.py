"""Stage the contents of the national app for height sampling and testing.

This is a link farm on the build drive. The installed app must always be
materialised, without links, into a separate distribution destination.
Paths in the old app and packed source tiles are never opened for writing.
"""
from pathlib import Path
import os,struct,json
from collections import Counter
from .terrain import SRC,full,areas,legacy,name,write,HOME
BASE=Path(os.environ['XC_ORIGINAL'])
ROOT=SRC.parent
PACK=ROOT/'pack'
BUILD=ROOT/'assembled'
RES=BUILD/'Resources'
BUDGET=250000000000

def packed_relief(folder):
    """Reject an index or compressed output surviving from an earlier survey."""
    from .codec.pack import digest
    from concurrent.futures import ThreadPoolExecutor
    report=json.loads((folder/'relief.json').read_bytes())
    raw=PACK/'Ridges';out=folder/'Ridges'
    data=(raw/'Index.bin').read_bytes()
    assert (out/'Index.bin').read_bytes()==data and digest(raw/'Index.bin')==report['index']
    sig,n,pages=struct.unpack_from('<8sII',data)
    assert sig==b'OSHILL01' and n==report['blocks'] and pages==report['pages']
    keys={name(x,y)for x,y in struct.iter_unpack('<ii',data[16:])}
    assert n==len(keys) and keys=={p.stem for p in out.glob('*.fine')}
    def verify(key):
        review=json.loads((folder/'native-validation'/(key+'.json')).read_bytes())
        assert review['codec']==report['codec'] and review['file']==key+'.fine'
        for src,sha,size in ((raw,'source','original'),(out,'packed','size')):
            path=src/review['file']
            assert path.stat().st_size==review[size]and digest(path)==review[sha],path
        return review['size']
    with ThreadPoolExecutor(3)as pool:
        assert len(data)+sum(pool.map(verify,sorted(keys)))==report['packed']
    print('Validated compact relief',n,pages,report['packed'],flush=True)
    return out

def inventory(include_derived=True,compact=None):
    src=HOME/'sky/Data'
    # Airspace is downloaded directly by the pilot. The staged application
    # must not inherit historical overlays or a developer's local cache.
    assert not list(src.glob('*.skychart'))
    # Pack/Finished owns only the pages whose colour changed. The other
    # sibling files in XC/ and Atlas/ are shared unchanged.
    updated=set((PACK/'Finished').glob('*.pages'))
    for p in BASE.rglob('*'):
        rel=p.relative_to(BASE)
        if not p.is_file() or any(s.startswith('.')for s in rel.parts):continue
        # The complete Environs stream supersedes the legacy close-detail
        # files. Development tools on a smaller subset still use those.
        if include_derived and rel.parts[:2]==('XC','Detail'):continue
        if p.suffix.lower() in {'.skychart','.aixm','.igc','.openair'}:continue
        if 'EG_AIP_DS' in p.name or p.name.lower() in ('airspace.geojson','uk-aip.zip','airspace.yaml','volumes.tsv'):raise ValueError(rel)
        if rel==Path('XC/Structures.bin'):p=PACK/'Connections/Structures.bin'
        elif rel.parent==Path('XC') and PACK/'Finished'/p.name in updated:
            p=PACK/'Finished'/p.name
            updated.remove(p)
        elif (src/rel).is_file():p=src/rel
        yield rel,p
    for x,y in sorted(areas):
        for ext in ('.pages','.dtm','.air','.may.jpg','.jpg'):
            p=PACK/'Atlas'/(name(x,y)+ext)
            if PACK/'Finished'/p.name in updated:
                p=PACK/'Finished'/p.name
                updated.remove(p)
            yield Path('Atlas')/p.name,p
    if updated:raise ValueError(('unplaced patches',len(updated),sorted(updated)[:3]))
    for directory,exts in [('Ridges',{'.bin','.fine'}),('Houses',{'.beds','.roof','.tint','.bin'}),
                           ('Environs',{'.bin','.site'}),('Surface',{'.bin','.tide','.pan','.fell'}),
                           ('Monuments',{'.bin'})]:
        if directory=='Monuments'and not include_derived and not (PACK/directory/'Index.bin').is_file():continue
        folder=packed_relief(compact) if directory=='Ridges'and compact else PACK/directory
        index=folder/'Index.bin'
        if directory in ('Ridges','Houses','Environs')or include_derived:assert index.is_file(),index
        if directory=='Ridges':
            data=index.read_bytes()
            coords={name(x,y)for x,y in struct.iter_unpack('<ii',data[16:])}
        for p in sorted(folder.iterdir()):
            if p.name.startswith('.')or p.suffix not in exts:continue
            # The access builder needs the underlying kerbs and buildings
            # only, even during a repeat build of the same launch files.
            if not include_derived and directory=='Houses' and p.name=='Access.bin':continue
            if directory=='Ridges' and p.suffix=='.fine' and p.stem not in coords:continue
            if directory=='Surface' and not include_derived and p.name not in ('Strips.bin','Crags.bin') and p.suffix not in ('.tide','.fell'):continue
            yield Path(directory)/p.name,p

def stage(complete=False,compact=None):
    RES.mkdir(parents=True,exist_ok=True)
    seen=set();bytes_by_area=Counter();extensions=Counter()
    for rel,p in inventory(complete,compact):
        if rel in seen:raise ValueError(('duplicate',rel))
        seen.add(rel)
        p=p.resolve(strict=True)
        assert p.is_file()and p.stat().st_size>0,p
        dst=RES/rel
        dst.parent.mkdir(exist_ok=True,parents=True)
        if not dst.is_symlink() or dst.readlink()!=p:
            if dst.exists()and not dst.is_symlink():raise IOError(dst)
            new=dst.with_name(dst.name+'.assembling')
            if new.is_symlink():new.unlink()
            new.symlink_to(p)
            new.replace(dst)
        bytes_by_area[rel.parts[0]if len(rel.parts)>1 else 'Common']+=p.stat().st_size
        extensions[p.suffix]+=1
    for dst in RES.rglob('*'):
        if dst.is_symlink()and dst.relative_to(RES)not in seen:dst.unlink()
        elif dst.is_file()and not dst.is_symlink():raise ValueError(('local resource in staging',dst))
    if complete:
        legacy_dir=RES/'XC/Detail'
        if legacy_dir.is_dir():
            if legacy_dir.is_symlink():raise ValueError('Unexpected local detail link')
            legacy_dir.rmdir()  # refuse a nonempty directory
    n=sum(bytes_by_area.values())
    report=dict(complete=complete,compact=bool(compact),total=n,files=len(seen),sections=dict(bytes_by_area),extension=dict(extensions))
    print(n,'bytes',len(seen),'files',dict(bytes_by_area))
    if n>BUDGET:raise RuntimeError("Budget exceeded")
    assert extensions['.roof']==extensions['.beds']==1968 and extensions['.tint']==1969
    assert extensions['.pages']==1937 and extensions['.site']==1968
    if complete:
        assert extensions['.fell']==1937
        assert Path('Houses/Access.bin') in seen and Path('Houses/Pavements.bin') in seen
        assert all(rel.parts[:2]!=('XC','Detail') for rel in seen)
        assert Path('Surface/Crags.bin') in seen and Path('Surface/Strips.bin') in seen
        assert extensions['.pan']==len(full),('missing aerial blocks',len(full)-extensions['.pan'])
    write(BUILD/'sizes.json',json.dumps(report,indent=2).encode())
    write(BUILD/'subset.bin',b'\1'*len(areas))
    return report

if __name__=='__main__':
    import argparse
    p=argparse.ArgumentParser()
    p.add_argument('--complete',action='store_true')
    p.add_argument('--compact',type=Path,nargs='?',const=ROOT/'compact')
    a=p.parse_args()
    stage(a.complete,a.compact)
