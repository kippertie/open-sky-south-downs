"""Run the Metal inspection binary as a separate app with the selected resources."""
from pathlib import Path
import argparse,plistlib,shutil,subprocess,tempfile
root=Path(__file__).resolve().parents[1]
def inspect(resources,shots,destination):
    # The vegetation and aircraft catalogues use the main bundle. Use the
    # selected scenery for those as well as for the survey and terrain.
    resources=resources.resolve(strict=True)
    assert (resources/'Catalogue').is_dir() and (resources/'Slope.metal').is_file()
    destination.mkdir(exist_ok=True,parents=True)
    with tempfile.TemporaryDirectory(dir=root/'build') as folder:
        app=Path(folder)/'Check Atlas.app/Contents'
        (app/'MacOS').mkdir(parents=True)
        (app/'Resources').symlink_to(resources,target_is_directory=True)
        info=plistlib.loads((root/'Info.plist').read_bytes())
        info.update(CFBundleIdentifier='uk.southdowns.treelab.opensky.atlascheck',
            CFBundleExecutable='Inspect',CFBundleDisplayName='Check Atlas')
        (app/'Info.plist').write_bytes(plistlib.dumps(info))
        exe=app/'MacOS/Inspect'
        shutil.copy(root/'build/XCMetalViews',exe)
        subprocess.run([exe,resources,shots,destination],check=True)
if __name__=='__main__':
    p=argparse.ArgumentParser()
    for key in ('resources','shots','destination'):p.add_argument(key,type=Path)
    inspect(**vars(p.parse_args()))
