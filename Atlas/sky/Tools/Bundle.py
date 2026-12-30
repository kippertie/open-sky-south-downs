"""Build a standalone Atlas app from a complete resource set.

The developer build uses a symlink-free, signed Atlas installation. The
build-side materialiser can use the independently validated staging index.
In both cases the output and input are distinct. Existing apps are kept.
"""
import ctypes,errno,hashlib,os,plistlib,shutil,subprocess,tempfile,time
from pathlib import Path
from collections import Counter
root=Path(__file__).resolve().parents[1]
build=root/'build'
LIMIT=250_000_000_000
PLANNER_RELIEF='PlannerRelief.png'
TOURING_ART=(PLANNER_RELIEF,'Tourer.jpg','Sailplane.jpg')
def stamp(*message):
    print(time.strftime('%H:%M:%S',time.gmtime()),*message,flush=True)
def activity_files(folder):
    """Require the 17 route/placement inputs and the four corresponding notices."""
    if folder.is_symlink() or not folder.is_dir():
        raise ValueError('Missing Activity folder. Supply a matching app or set ATLAS_ACTIVITY.')
    manifest=root/'Tools/activity-sha256.txt'
    entries=[line.split('  ',1) for line in manifest.read_text().splitlines() if line.strip()]
    expected={file:digest for digest,file in entries}
    if len(entries)!=21 or len(expected)!=21 or set(expected)!={p.name for p in folder.iterdir()}:
        raise ValueError('Activity does not match the file list for this edition')
    result=[]
    for name,digest in expected.items():
        p=folder/name
        if p.is_symlink() or not p.is_file():
            raise ValueError('Unexpected activity entry '+name)
        with p.open('rb') as f:
            if hashlib.file_digest(f,'sha256').hexdigest()!=digest:
                raise ValueError('Incorrect activity file '+name)
        result.append(p)
    return result

def validate(path,links=False,require_activity=True):
    if not path.is_dir() or path.is_symlink():raise ValueError('Missing Atlas resources')
    seen=Counter()
    for obj in path.rglob('*'):
        if obj.is_symlink() and (not links or not obj.is_file()):raise ValueError('Unexpected link '+str(obj))
        if obj.name.startswith('.'):continue
        if obj.is_dir():continue
        if not obj.is_file() or not obj.stat().st_size:raise ValueError('Invalid file '+str(obj))
        k=obj.name.lower()
        if (obj.suffix.lower() in ('.zip','.aip','.skychart','.aixm','.igc','.openair','.gpx') or 'eg_aip_ds' in k
            or k in ('airspace.geojson','airspace.yaml','volumes.tsv','events-2026.geojson')):
            raise ValueError('Unexpected chart or personal data '+k)
        seen[obj.suffix]+=1
    for ext,expected in {'.pan':1968,'.site':1968,'.roof':1968,'.beds':1968,'.tint':1969,'.pages':1937,'.fell':1937}.items():
        if seen[ext]!=expected:raise ValueError(('incomplete scenery',ext,seen[ext],expected))
    for p in ('Open Sky licence.txt','Airspace.txt','Data-licences.txt','Lasham XC.txt','Rights of way.txt',
              'Britain/Index.bin','Ridges/Index.bin','Environs/Index.bin','Surface/Index.bin',
              'Monuments/Index.bin','Houses/Index.bin','Houses/Access.bin','Houses/Plots.bin','Houses/Pavements.bin',
              'Surface/Crags.bin','Surface/Strips.bin','XC/Structures.bin','Downs.bin'):
        if not (path/p).is_file():raise ValueError('Missing '+p)
    if (path/'XC/Detail').exists():raise ValueError('Unexpected duplicate local scenery')
    if require_activity:activity_files(path/'Activity')
    return seen

def copy(src,dst):
    # Never hard-link. macOS copies unchanged data on write on APFS.
    if dst.is_symlink() or dst.exists():raise FileExistsError(dst)
    if src.stat().st_dev==dst.parent.stat().st_dev and clone:
        if not clone(os.fsencode(src),os.fsencode(dst),0):return
        if ctypes.get_errno() not in (errno.ENOTSUP,errno.EXDEV,errno.EINVAL):raise OSError(ctypes.get_errno(),str(dst))
    shutil.copyfile(src,dst)
clone=getattr(ctypes.CDLL(None,use_errno=True),'clonefile',None)
def signatures(path):
    subprocess.run(['codesign','--verify','--strict','--deep','--verbose=2',path],check=True)

def install(files,target,binary,materialise=False,activity=None,require_clone=False):
    if target.exists() or target.is_symlink():raise FileExistsError('Existing release kept at '+str(target))
    target.parent.mkdir(exist_ok=True,parents=True)
    if files.resolve() in target.resolve().parents:raise ValueError('Choose an independent output path')
    expected=validate(files,materialise,require_activity=activity is None)
    extra=[]
    if activity is not None:
        if (files/'Activity').exists() or (files/'Activity').is_symlink():
            raise ValueError('Source already has an Activity folder')
        extra=activity_files(activity)
        expected.update(p.suffix for p in extra)
    if require_clone and (not clone or files.stat().st_dev!=target.parent.stat().st_dev):
        raise ValueError('This installation requires same-volume APFS copies')
    info=plistlib.loads((root/'Info.plist').read_bytes())
    if info['CFBundleIdentifier']!='uk.southdowns.treelab.opensky.atlas':raise ValueError('Unexpected product')
    # Replacement artwork, notices and GPU code belong to this build.
    patches={}
    for base in ('Notices','Data'):
        for src in (root/base).glob('*'):
            if src.suffix not in ('.txt','.metal','.h'):continue
            prior=patches.get(src.name)
            if prior and prior.read_bytes()!=src.read_bytes():
                raise ValueError('Conflicting copy in Data and Notices. Regenerate the app notes: '+src.name)
            patches[src.name]=src
    edition='Build '+info['CFBundleVersion']
    for k in ('Data-licences.txt','Lasham XC.txt'):
        if edition not in patches[k].read_text()[:140]:
            raise ValueError('Out-of-date build information in '+k)
    patches['Open Sky licence.txt']=root/'LICENSE'
    new_art=[]
    if info['CFBundleVersion'] in ('280711','280712','280713'):
        for name in TOURING_ART:
            local=root/'Data'/name
            installed=files/name
            if local.is_symlink() or (local.exists() and not local.is_file()):
                raise ValueError('Invalid build artwork '+name)
            if installed.exists() and not installed.is_file():
                raise ValueError('Invalid installed artwork '+name)
            if local.is_file():
                if not local.stat().st_size:raise ValueError('Empty '+name)
                patches[name]=local
                if not installed.is_file():
                    new_art.append(local)
                    expected.update([local.suffix])
            elif not installed.is_file():
                raise ValueError('Missing '+name+'. Use a complete 280711, 280712 or 280713 app or the local build artwork.')
    with tempfile.TemporaryDirectory(prefix='Atlas-',dir=target.parent) as staging:
        app=Path(staging)/target.name
        contents=app/'Contents';out=contents/'Resources'
        out.mkdir(parents=True);(contents/'MacOS').mkdir()
        count=total=0
        for p in sorted(files.rglob('*')):
            rel=p.relative_to(files)
            if not p.is_file() or any(q.startswith('.') for q in rel.parts):continue
            source=patches.get(str(rel),p).resolve(strict=True)
            dst=out/rel;dst.parent.mkdir(parents=True,exist_ok=True)
            if require_clone and str(rel) not in patches and source.stat().st_size>10_000_000:
                if source.stat().st_dev!=target.parent.stat().st_dev:
                    raise ValueError('Source and target differ for '+str(rel))
                if clone(os.fsencode(source),os.fsencode(dst),0):
                    raise OSError(ctypes.get_errno(),str(dst))
            else:
                copy(source,dst)
            st=dst.stat()
            if st.st_size!=source.stat().st_size or source.samefile(dst):raise RuntimeError(rel)
            count+=1;total+=st.st_size
            if count%4000==0:stamp('app files',count,round(total/1e9,2),'GB')
        for art in new_art:
            copy(art,out/art.name)
            count+=1;total+=art.stat().st_size
        if extra:
            (out/'Activity').mkdir()
            for p in extra:
                copy(p,out/'Activity'/p.name)
                count+=1;total+=p.stat().st_size
        for name,p in patches.items():
            if (out/name).read_bytes()!=p.read_bytes():raise ValueError('Notice or shader mismatch '+name)
        if expected!=validate(out):raise ValueError('Resource mismatch')
        shutil.copyfile(root/'Info.plist',contents/'Info.plist')
        exe=contents/'MacOS'/info['CFBundleExecutable']
        shutil.copyfile(binary,exe);exe.chmod(0o755)
        stamp('Signing',count,'resources',total,'bytes')
        subprocess.run(['codesign','--force','--sign','-','--timestamp=none',app],check=True)
        signatures(app)
        size=sum(p.stat().st_size for p in app.rglob('*')if p.is_file())
        if size>LIMIT:raise ValueError('Application exceeds 250 GB')
        if target.exists() or target.is_symlink():raise FileExistsError(target)
        app.rename(target)
        stamp('Installed',size,'bytes',target)
        return size

def main():
    if not os.environ.get('SKY_RESOURCES'):
        raise SystemExit('Set SKY_RESOURCES to a complete Open Sky Atlas.app. See README.md.')
    source=Path(os.environ['SKY_RESOURCES']).expanduser().resolve(strict=True)
    dest=Path(os.environ.get('ATLAS_DESTINATION',build/'Open Sky Atlas.app')).expanduser()
    if source.suffix!='.app' or dest.suffix!='.app':raise ValueError('Expected a .app path')
    if dest.resolve()==source or source in dest.resolve().parents:raise ValueError('Use another folder for the output')
    signatures(source)
    src=source/'Contents/Resources'
    binary=Path(os.environ.get('ATLAS_EXECUTABLE',build/'verify/SouthDowns')).resolve(strict=True)
    external=os.environ.get('ATLAS_ACTIVITY')
    install(src,dest,binary,activity=Path(external).expanduser() if external else None)
if __name__=='__main__':main()
