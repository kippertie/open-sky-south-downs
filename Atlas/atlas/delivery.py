"""Materialise the full-size release on the build volume and verify the copy."""
from pathlib import Path
import argparse,json,os,shutil,struct
from sky.Tools import Bundle
from airspace.audit import check
from .archive import pack
from .terrain import SRC,HOME,write,stamp

ROOT=SRC.parent
NAME='Open Sky Atlas'
LIMIT=250_000_000_000

def verified():
    source=ROOT/'assembled'
    stats=json.loads((source/'sizes.json').read_bytes())
    assert stats['complete'] and stats['compact'] and stats['total']<LIMIT
    assert stats['extension']['.pan']==1968
    # This guards the provenance of the build-side visibility report.
    # No chart copy or runtime expiry is ever attached to the scenery.
    from .current_vista import check as review
    coverage=json.loads((SRC/'metrics/delivered.json').read_bytes())
    assert coverage['actual'] and not coverage['interim'] and coverage['reviewed_sightlines']
    assert coverage['sightline_id']==review(ROOT.parent/'cache/metrics/sightline')
    statsNative=json.loads((SRC/'metrics/verify_pack/adjacency.json').read_bytes())
    assert not statsNative['blocks'] and statsNative['totals']['bad_blocks']==0
    report=json.loads((ROOT/'compact/relief.json').read_bytes())
    assert statsNative['totals']['disagreement']==statsNative['totals']['peak_delta']==0
    assert statsNative['totals']['pages']==report['pages'] and report['packed']==stats['sections']['Ridges']
    views=json.loads((SRC/'metrics/revision/views-progress.json').read_bytes())
    assert views['current']==1968 and views['queued']==0 and views['pending']==0
    house,access=source/'Resources/Houses/Index.bin',source/'Resources/Houses/Access.bin'
    assert struct.unpack_from('<8sII',house.read_bytes())[1]==1968 and access.stat().st_size>16
    from .path_audit import validate
    validate(access)
    return source/'Resources'

def install(dest,binary):
    files=verified()
    dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.parent.stat().st_dev!=files.stat().st_dev:raise ValueError('Select a folder on the build volume')
    # The app uses independent copy-on-write copies of the validated data.
    if shutil.disk_usage(dest.parent).free<270e9:raise ValueError('Leave room for the ZIP64 download')
    folder=os.environ.get('ATLAS_ACTIVITY')
    size=Bundle.install(files,dest,binary,materialise=True,activity=Path(folder) if folder else None)
    check(dest)
    write(dest.parent/'app.json',json.dumps(dict(bytes=size,signature='ad hoc',build=280713)).encode())

def archive(dest,app):
    assert app.is_dir()and app.suffix=='.app'
    Bundle.validate(app/'Contents/Resources')
    Bundle.signatures(app)
    _write_archive(dest,app)

def _write_archive(dest,app):
    # Bundle.install and archive both call Bundle.signatures immediately
    # before this step. One pass is sufficient in a joint release.
    sha=pack(app,dest,reserve=30_000_000_000,limit=LIMIT)
    write(dest.parent/'download.json',json.dumps(dict(bytes=dest.stat().st_size,sha256=sha,build=280713)).encode())
    write(dest.with_suffix('.sha256'),(sha+'  '+dest.name+'\n').encode())

def main():
    if not __debug__:raise RuntimeError('Run without -O')
    p=argparse.ArgumentParser()
    p.add_argument('mode',choices=['install','archive','check','release'])
    p.add_argument('--destination',type=Path,default=ROOT.parent/'delivery'/'Open Sky Atlas 280713')
    p.add_argument('--binary',type=Path,default=HOME/'sky/build/atlasfinal/SouthDowns')
    args=p.parse_args()
    root=args.destination
    app=root/(NAME+'.app')
    if args.mode in ('install','release'):
        install(app,args.binary)
        if args.mode=='release':_write_archive(root/(NAME+' - Mac.zip'),app)
    if args.mode=='archive':archive(root/(NAME+' - Mac.zip'),app)
    if args.mode=='check':
        print(Bundle.validate(verified(),True,require_activity=False))
        print(Bundle.validate(app/'Contents/Resources'))
        check(app)
        Bundle.signatures(app)
if __name__=='__main__':main()
