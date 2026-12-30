"""Package the Atlas developer files from a positive list, never a whole checkout."""
from pathlib import Path
import argparse,json,os,shutil,tempfile,zipfile
from .archive import pack
from airspace.audit import check

BASE=Path(__file__).resolve().parents[1]
ROOT={'LICENSE','README.md','requirements.txt','domain.py','extent.json','initial.json','region.json'}
APP={'Info.plist','LICENSE','README.md','README-upstream.md','Weather.md','CONTRIBUTING.md','Makefile'}
APP_TYPES={'.txt','.metal','.h','.hpp','.cpp','.mm','.sh','.mk','.py','.md'}
CODE={'.py','.c','.sh','.cpp','.hpp','.sql'}
TOOLS={'architecture','audit','bake','britain','airfields','elevation','landmarks','lowlevel',
       'satellite','structures','traffic','vector'}
SURVEYS={'blocks.json','bake.json','belts.json','grids.json','uplands.json',
         'towns/crossing_references.json','clubs/club_references.json'}
ACTIVITY={
    'air/Air-data-notice.txt','air/study/Air-study-data-notice.txt','birds/Bird-data-notice.txt',
    'film/greatbritain/britain.list','film/greatbritain/locations.tsv',
    'film/edition/britain.list','film/edition/locations.tsv','film/edition/tourer.list',
    'credits/Activity credits.txt','film/britain.list','film/locations.tsv','gallery/curate.json',
    'gallery/guide.html','gallery/guide.js','gallery/subjects.json','grazing/build.mk',
    'grazing/surveys/gb_livestock_6km.tsv','grazing/surveys/habitat/build_report.json',
    'grazing/surveys/habitat/validation.json','grazing/surveys/sources.json','grazing/surveys/validation.json',
    'places/emitters.json','places/gatherings.json','residences/streets.list','residences/study.list',
    'residences/towns.list','roads/composition/fleet-uk.json','roads/composition/model-shapes.csv',
    'roads/heavy-vehicle-clock-2025.json','roads/regression.txt','water/variants.json'
}
OTHER={'airfields/circuits.csv','britain/tour.txt','britain/low.txt','britain/imagery/selected.txt',
       'lowlevel/tour.txt','lowlevel/rights/ways.sources','landmarks/views.txt'}
SKIP={'__pycache__','build','.git','node_modules','cache','pack','layers','update'}
def wanted(relative):
    if any(v.startswith('.') or v in SKIP for v in relative.parts):return False
    if len(relative.parts)==1:return relative.name in ROOT
    top=relative.parts[0]
    rest=Path(*relative.parts[1:]).as_posix()
    ext=relative.suffix
    if top=='sky':
        return rest in APP or (relative.parts[1] in ('Bake','Tools','Tests','src','Notices','Data') and ext in APP_TYPES)
    if top=='atlas':
        return (ext in CODE or ext in {'.md','.txt'} or rest in SURVEYS) and not rest.startswith('monuments/parishes/audit/')
    if top=='activity':
        return ext in CODE or ext=='.md' or rest in ACTIVITY
    if top=='airspace':
        return rest in ('README.md','Reuse.md','audit.py')
    return (top in TOOLS and ext in CODE) or relative.as_posix() in OTHER

def selection():
    for name in sorted(ROOT):yield Path(name)
    for tree in sorted(TOOLS|{'activity','airspace','atlas','sky'}):
        folder=BASE/tree
        if folder.is_symlink():raise ValueError(folder)
        for source,dirs,files in os.walk(folder,followlinks=False):
            here=Path(source)
            dirs[:]=sorted(q for q in dirs if q not in SKIP and not q.startswith('.') and not (here/q).is_symlink())
            for fn in sorted(files):
                path=(here/fn).relative_to(BASE)
                if wanted(path):yield path

def copy(dest):
    paths=list(selection())
    if not (set(Path(x) for x in OTHER)|{Path('atlas')/x for x in SURVEYS}|{Path('activity')/x for x in ACTIVITY})<=set(paths):
        raise ValueError('Missing input manifest')
    for f in paths:
        p=BASE/f
        if p.is_symlink()or p.resolve()!=p or not p.is_file():raise ValueError(f)
        source=p.read_text(encoding='utf-8')
        # Compose these markers so this file can check itself.
        if any(x in source for x in ('/Use'+'rs/', '/Vol'+'umes/Backups manual', '\x00',
                                      'BEGIN OPENSSH'+' PRIVATE KEY','BEGIN RSA'+' PRIVATE KEY')):
            raise ValueError('Review local path or non-source data in '+str(f))
        if f.suffix=='.py':compile(source,str(f),'exec')
        if f.suffix=='.json':json.loads(source)
        target=dest/f
        target.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(p,target)
        target.chmod(0o755 if p.stat().st_mode&0o111 else 0o644)
    check(dest)
    return len(paths)

def release(output):
    if output.exists() or output.is_symlink() or output.with_suffix('.sha256').exists():raise FileExistsError(output)
    output.parent.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=output.parent,prefix='Source-') as tmp:
        folder=Path(tmp)/'Open Sky Atlas Source'
        total=copy(folder)
        print('Source files',total,flush=True)
        sha=pack(folder,output,limit=60_000_000)
        check(output)
        output.with_suffix('.sha256').write_text(sha+'  '+output.name+'\n')
if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('archive',type=Path)
    args=parser.parse_args()
    release(args.archive)

