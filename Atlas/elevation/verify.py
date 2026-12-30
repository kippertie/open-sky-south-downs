"""Compile and run cross-country terrain, structure, contact and weather tests.

This creates a temporary command-line test harness with links to real resources.
The build and application are left untouched. Use --code-only to test the
survey reader and the compiled footprint before acquiring any data.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

HERE=Path(__file__).resolve().parent
WORK=HERE.parent


def run(args,**kw):
    print(' '.join(map(str,args)),flush=True)
    return subprocess.run(args,check=True,**kw)


def verify(opts,root):
    env=os.environ.copy()
    env.update(ASAN_OPTIONS='detect_leaks=0',UBSAN_OPTIONS='halt_on_error=1')
    src=opts.src.resolve()
    flags=['-std=c++17','-I',src,'-Wno-deprecated-declarations']
    if opts.san:flags+=['-O1','-g','-fsanitize=address,undefined','-fno-omit-frame-pointer']
    else:flags+=['-O3']

    def compile_to(name,sources,extra=()):
        binary=root/name
        run([opts.cxx,*flags,*extra,*sources,'-o',binary])
        return binary

    run([sys.executable,HERE/'test_heights.py'])
    domain=compile_to('domain',[HERE/'domain_test.cpp'])
    run([domain],env=env)
    if opts.code_only:return

    data=root/'Data'
    xc=data/'XC'
    xc.mkdir(parents=True)
    def link(target,location):
        if not target.is_file():raise FileNotFoundError(target)
        location.symlink_to(target.resolve())
    for name in ('Downs.bin','AirSurface.bin','Air50.bin','LashamHeight.bin','Range.bin','Skyline.bin','Crest.bin'):
        link(opts.original/name,data/name)
    for name in ('Far.dtm','Structures.bin','Architecture.bin'):
        link(opts.pack/name,xc/name)
    region=json.loads((WORK/'region.json').read_text())
    for e,n in region:
        for suffix in ('dtm','air'):
            name=f'{e}_{n}.{suffix}'
            link(opts.pack/name,xc/name)

    engine=[src/'Weather.cpp',src/'Land.cpp']
    probe=compile_to('probe',engine+[HERE/'probe.cpp'])
    # Reject incomplete delivery. These are disposable temporary symlinks.
    for name in ('Far.dtm','Structures.bin','Architecture.bin',*(f'{region[-1][0]}_{region[-1][1]}.{s}' for s in ('dtm','air'))):
        (xc/name).unlink()
        result=subprocess.run([probe,data,'terrain'],env=env,capture_output=True)
        # Architecture is optional for earlier XC packs, but an existing
        # file must be complete. All other terrain inputs are mandatory.
        if result.returncode!=(0 if name=='Architecture.bin' else 2):
            raise AssertionError(f'Unexpected exit {result.returncode} when missing {name}')
        (xc/name).write_bytes(b'bad')
        result=subprocess.run([probe,data,'terrain'],env=env,capture_output=True)
        if result.returncode!=2:
            raise AssertionError(f'Unexpected exit {result.returncode} on truncated {name}')
        (xc/name).unlink()
        link(opts.pack/name,xc/name)
    run([probe,data,*(['terrain'] if opts.quick else [])],env=env)
    seams=compile_to('seams',[src/'Land.cpp',HERE/'terrain_test.cpp'])
    run([seams,data],env=env)
    structures=compile_to('structures',[src/'Land.cpp',WORK/'structures/test.cpp'])
    run([structures,xc/'Structures.bin'],env=env)
    run([structures,data],env=env)
    if opts.quick:return
    clouds=compile_to('clouds',engine+[HERE/'cloud_test.cpp'])
    run([clouds,data],env=env)
    parallel=compile_to('parallel',engine+[HERE/'compare.cpp'])
    serial=compile_to('serial',engine+[HERE/'compare.cpp'],['-DOPEN_SKY_SERIAL_WEATHER'])
    expected=run([serial,data],env=env,stdout=subprocess.PIPE).stdout
    actual=run([parallel,data],env=env,stdout=subprocess.PIPE).stdout
    if actual!=expected:raise AssertionError('Serial and parallel weather states differ')
    print(actual.decode(),end='')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--src',type=Path,default=WORK/'sky/src')
    p.add_argument('--original',type=Path,default=Path(os.environ.get('XC_ORIGINAL',WORK/'original')))
    p.add_argument('--pack',type=Path,default=Path(os.environ.get('XC_PACK',WORK/'pack/XC')))
    p.add_argument('--quick',action='store_true',help='Run terrain and structure tests, skip weather')
    p.add_argument('--code-only',action='store_true',help='Run reader and domain tests without a pack')
    p.add_argument('--san',action='store_true',help='Enable address and undefined behaviour sanitizers')
    p.add_argument('--cxx',default=os.environ.get('CXX','clang++'))
    with tempfile.TemporaryDirectory() as d:
        verify(p.parse_args(),Path(d))
    print('All requested checks passed.')
