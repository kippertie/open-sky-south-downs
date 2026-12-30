"""Run the native scene capture in a private temporary bundle.
NSBundle and the renderer must see the same catalogue and shader set.
"""
import argparse,sys,tempfile,subprocess,shutil,plistlib
from pathlib import Path
def render(engine,resources,*args):
    if not resources.is_dir():raise FileNotFoundError(resources)
    with tempfile.TemporaryDirectory(prefix='OpenSkyRender-')as folder:
        app=Path(folder)/'Atlas Views.app/Contents'
        (app/'MacOS').mkdir(parents=True)
        (app/'Resources').symlink_to(resources.resolve(),target_is_directory=True)
        info=plistlib.loads((Path(__file__).resolve().parents[1]/'Info.plist').read_bytes())
        info.update(CFBundleIdentifier='uk.southdowns.treelab.opensky.activitycheck',CFBundleExecutable='ActivityCheck',CFBundleDisplayName='Atlas Views')
        (app/'Info.plist').write_bytes(plistlib.dumps(info))
        exe=app/'MacOS/ActivityCheck'
        shutil.copy(engine,exe)
        return subprocess.call([exe,resources,*args])
if __name__=='__main__':
    sys.exit(render(Path(sys.argv[1]),Path(sys.argv[2]).resolve(),*sys.argv[3:]))
