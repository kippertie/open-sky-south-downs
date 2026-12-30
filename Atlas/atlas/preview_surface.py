"""Build a disposable, independently indexed preview of finished aerial files.

No worker, test or viewer needs to change a live render or a prior product.
Use a dedicated short profile name per comparison. Never use for delivery.
"""
from pathlib import Path
import argparse,os,re
from .surface.format import index,PACK,entry
from .terrain import SRC,full,name

def stage(profile,replace=None,like=None,compact=False,hills=False,access=None):
    assert re.fullmatch(r'[A-Za-z][A-Za-z0-9-]{0,42}',profile)
    root=SRC/'study'/'aerial-previews'/profile
    dst=root/'Resources'
    sun=dst/'Surface'
    sun.mkdir(parents=True,exist_ok=True)
    def link(at,target):
        if not at.is_symlink():at.symlink_to(target)
        assert at.readlink()==target and target.exists()
    for p in (SRC.parent/'assembled/Resources').iterdir():
        # XCImages walks from XC/../Surface. A directory-level symlink
        # there silently resolves to the control build without a catalogue.
        if p.name=='XC':
            xc=dst/'XC'
            assert not xc.is_symlink(),xc
            xc.mkdir(exist_ok=True)
            for q in p.iterdir():
                if not q.name.startswith('.'):link(xc/q.name,q)
        elif p.name=='Houses' and access:
            d=dst/'Houses'
            assert not d.is_symlink()
            d.mkdir(exist_ok=True)
            for q in p.iterdir():
                if not q.name.startswith('.')and q.name!='Access.bin':link(d/q.name,q)
            link(d/'Access.bin',Path(access).resolve(strict=True))
        elif p.name=='Ridges' and compact:
            remap=SRC.parent/'compact/Ridges'
            assert (remap/'Index.bin').read_bytes()==(p/'Index.bin').read_bytes()
            link(dst/p.name,remap)
        elif p.name not in ('Surface','.DS_Store'):link(dst/p.name,p)
    for p in sorted((PACK/'Surface').glob('*.tide')):link(sun/p.name,p)
    link(sun/'Strips.bin',PACK/'Surface/Strips.bin')
    for asset in ('Crags.bin',):
        if (PACK/'Surface'/asset).is_file():link(sun/asset,PACK/'Surface'/asset)
    if hills:
        for folder in (SRC.parent/'patch/Surface',PACK/'Surface'):
            for p in folder.glob('*.fell'):
                if not (sun/p.name).is_symlink():link(sun/p.name,p)
    if replace:
        assert re.fullmatch(r'[A-Za-z][A-Za-z0-9-]{0,42}',replace)
        for p in (SRC/'study'/'aerial-samples'/replace).glob('*.pan'):link(sun/p.name,p)
    if like:assert re.fullmatch(r'[A-Za-z][A-Za-z0-9-]{0,42}',like)
    source=root.parent/like/'Resources/Surface' if like else PACK/'Surface'
    for p in sorted(source.glob('*.pan')):
        if not (sun/p.name).is_symlink():link(sun/p.name,p)
    info=index(sun)
    assert (dst/'XC/../Surface/Index.bin').samefile(sun/'Index.bin')
    print(profile,info,flush=True)

if __name__=='__main__':
    a=argparse.ArgumentParser()
    a.add_argument('profile')
    a.add_argument('--replace')
    a.add_argument('--like')
    a.add_argument('--compact',action='store_true')
    a.add_argument('--hills',action='store_true')
    a.add_argument('--access')
    args=a.parse_args()
    stage(args.profile,args.replace,args.like,args.compact,args.hills,args.access)
