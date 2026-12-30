"""Render and check all production models from the same simulator sources.

Run in a dedicated scratch directory. The current edition is self contained.
An earlier edition is optional and used only for exact matches.
"""
import argparse
import csv
import json
from pathlib import Path
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

from levels import make

HERE=Path(__file__).resolve().parent
SKY=HERE.parents[1]/'sky'
TEST=SKY/'Tests'

def run(*args, **options):
    subprocess.run([str(x) for x in args], check=True, **options)

def compile_tools(work, photos):
    flags=['clang++','-mmacosx-version-min=13','-std=c++17','-O3','-fblocks',
           '-DSOUTH_DOWNS_PILOT','-I',SKY/'src']
    def obj(source):
        dest=work/(source.name+'.o')
        run(*flags,'-c',source,'-o',dest)
        return dest
    with ThreadPoolExecutor(max_workers=4) as pool:
        objects=list(pool.map(obj,[TEST/'Exhibit.cpp',*(SKY/'src'/(i+'.cpp') for i in ['Life','Weather','Land'])]))
    run(*flags,TEST/'LevelCheck.cpp',*objects,'-lz','-o',work/'levels')
    if photos:
        pkg=subprocess.check_output(['brew','--prefix','webp'],text=True).strip()
        run(*flags,'-I',Path(pkg)/'include','-L',Path(pkg)/'lib','-fobjc-arc',TEST/'Exhibit.mm',*objects,
            '-framework','Metal','-framework','Foundation','-lwebp','-lz','-o',work/'Exhibit')

def prepare(work):
    entries=json.loads((HERE/'subjects.json').read_text())
    seen=set()
    with (work/'current.txt').open('w') as out:
        for item in entries:
            photos=[]
            for caption,line in item['pictures']:
                key=line.split()[0]
                if not re.fullmatch(r'[a-z0-9-]+',key) or key in seen:raise ValueError(key)
                seen.add(key)
                photos.append([key,caption])
                print(line,file=out)
            item['pictures']=photos
    (work/'current.json').write_text(json.dumps(entries,ensure_ascii=False))
    make(work,['current'],work/'poses',True)
    make(work,['current'],work/'current-distance',False,True)

def check(work,stem):
    base=work/stem
    result=base.with_suffix('.metrics.csv')
    run(work/'levels',base.with_suffix('.txt'),result)
    with result.open() as f:
        rows={r['view']:r for r in csv.DictReader(f)}
    with base.with_suffix('.csv').open() as f:
        expect=[r['view'] for r in csv.DictReader(f)]
    if list(rows)!=expect:raise ValueError('Mismatched views')
    for key,row in rows.items():
        if int(row['degenerate']) or int(row['triangles'])<=0:raise ValueError(key+' failed geometry check')
    print(f"{len(rows):,} views checked, {sum(int(r['triangles']) for r in rows.values()):,} triangles")

def main():
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument('work',type=Path)
    cli.add_argument('--photos',action='store_true',help='Render WebP views and generate both gallery formats')
    cli.add_argument('--prepare-only',action='store_true')
    cli.add_argument('--earlier',type=Path,help='Previous working directory with current.txt and current/*.webp')
    args=cli.parse_args()
    work=args.work.resolve()
    work.mkdir(exist_ok=True,parents=True)
    if args.earlier and args.earlier.resolve()==work:cli.error('Supply an independent earlier directory')
    prepare(work)
    if args.prepare_only:return
    compile_tools(work,args.photos)
    for stem in ('poses','current-distance'):check(work,stem)
    if not args.photos:return
    for stem,width,samples,quality in [('current-distance',990,16,89),('current',1440,32,91)]:
        run(work/'Exhibit',TEST/'Exhibit.metal',work/(stem+'.txt'),work/stem,width,samples,quality)
    mark=work/'current.previous'
    mark.unlink(missing_ok=True)
    if args.earlier:
        import shutil
        old=args.earlier.resolve()
        shutil.copy2(old/'current.txt',work/'earlier.txt')
        shutil.copytree(old/'current',work/'earlier',dirs_exist_ok=True)
        mark.write_text('earlier\n')
    from publish import assemble
    assemble(work,['current'],work)
    for viewer in [work/'site'/'gallery.html',work/'Open Sky Atlas - Model gallery.html']:
        run(sys.executable,HERE/'check.py',work,viewer)

if __name__=='__main__':main()
