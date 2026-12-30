"""Stage an isolated local probe with a subset of complete 12 km Atlas blocks.
Never follow a link to overwrite any piece of the original app.
"""
import sys,os,json,shutil,plistlib,stat
from pathlib import Path
home=Path(__file__).resolve().parents[1]
prev=Path(os.environ['XC_ORIGINAL'])
cache=Path(os.environ['XC_CACHE']).parent
qa=home.parent/'atlas-check'
app=qa/'Survey.app/Contents'
src=home/'sky'
def link(p,d):
    if d.is_symlink():
        if d.readlink()==p:return
        d.unlink()
    if not d.exists():d.symlink_to(p)
def main():
    dest=app/'Resources'
    for folder in [qa/'proof',dest/'XC',dest/'Atlas',app/'MacOS']:folder.mkdir(exist_ok=True,parents=True)
    for p in dest.glob('*.skychart'):
        if p.is_symlink():p.unlink()
        else:raise ValueError(('private data in preview',p))
    for f in prev.iterdir():
        if f.suffix.lower() in ('.skychart','.aixm','.openair','.igc'):continue
        if f.name=='XC':
            for a in f.iterdir():
                power=cache/'pack/Connections/Structures.bin'
                patched=cache/'stage/Finished'/a.name
                link(patched if patched.is_file()else power if a.name=='Structures.bin' and power.is_file()else a,dest/'XC'/a.name)
            continue
        p=src/'Data'/f.name
        link(p if p.is_file()else f,dest/f.name)
    for folder in ['Ridges','Houses','Environs','Surface','Monuments']:
        srcdir=cache/'stage'/folder
        if srcdir.exists():link(srcdir,dest/folder)
    stamp=plistlib.loads((src/'Info.plist').read_bytes())
    stamp.update(CFBundleIdentifier='uk.southdowns.treelab.opensky.atlasprobe',CFBundleExecutable='Survey',CFBundleDisplayName='Open Sky Atlas test')
    (app/'Info.plist').write_bytes(plistlib.dumps(stamp))
    files=json.load(open(home/'atlas/blocks.json'))
    mode=bytearray()
    for x,y in files:
        base=f'{x}_{y}'
        for d in [cache/'pack/Atlas',cache/'stage/trial']:
            if not (d/(base+'.pages')).is_file():continue
            for ext in ['.pages','.air','.dtm','.jpg','.may.jpg']:
                p=d/(base+ext)
                assert p.exists()
                patched=cache/'stage/Finished'/p.name
                link(patched if patched.is_file()else p,dest/'Atlas'/p.name)
            mode.append(1);break
        else:mode.append(0)
    (qa/'subset.bin').write_bytes(mode)
    print('Atlas blocks',sum(mode))
    exe=src/'build/XCMetalViews'
    if exe.exists():
        temp=app/'MacOS/Survey.new'
        shutil.copyfile(exe,temp);temp.chmod(0o755);temp.replace(app/'MacOS/Survey')
if __name__=='__main__':main()
