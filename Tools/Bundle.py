"""Build from the checked-out code and the published Open Sky scenery."""
from pathlib import Path
import hashlib, os, shutil, subprocess, tempfile, zipfile

root = Path(__file__).resolve().parents[1]
build = root / 'build'
target = build / 'South Downs Open Sky.app'
archive = 'South-Downs-Open-Sky-0.28.7.zip'
scenery_zips = {
    'ed7b3140e7e2d530c663c2831283a4e1dd79b158d24b807eccf23d9fa7e1f8c8',  # 0.28.7
    '3a013977ed81038007c1060d0c5e98a598d7f2ce540bb5f0533a54b2113c5fc0',  # 0.28.1
    '6d1c59605940817659d359f29b8e542b17a7e924a44ae0a219eb18a6a013c673',  # 0.28
}
source = Path(os.environ.get('SKY_RESOURCES', Path.home()/'Downloads'/archive)).expanduser()
prefix = 'South Downs Open Sky/South Downs Open Sky.app/Contents/Resources/'

def digest(f):
    sha = hashlib.sha256()
    with f.open('rb') as s:
        for b in iter(lambda: s.read(2**20), b''):
            sha.update(b)
    return sha.hexdigest()

def resources(out):
    if source.is_dir() and source.suffix == '.app':
        inp = source / 'Contents/Resources'
        if source.resolve() == target.resolve():
            raise SystemExit('Choose a separate installed copy as the resource source.')
        subprocess.run(['codesign','--verify','--deep','--strict',source], check=True)
        if not (inp/'LashamTiles.bin').is_file() or not (inp/'Retriever.bin').is_file():
            raise SystemExit('Use Open Sky 0.28, 0.28.1 or 0.28.7.')
        if any(p.is_symlink() for p in inp.rglob('*')):
            raise SystemExit('Unexpected link in input resources.')
        subprocess.run(['cp', '-cR', inp, out], check=True)
    elif source.is_file():
        if digest(source) not in scenery_zips:
            raise SystemExit('ZIP checksum mismatch. Use a published Open Sky ZIP listed in README.md.')
        with zipfile.ZipFile(source) as z:
            for item in z.infolist():
                if not item.filename.startswith(prefix) or item.is_dir():
                    continue
                name = item.filename[len(prefix):]
                path = out / name
                if not name or Path(name).is_absolute() or '..' in Path(name).parts:
                    raise ValueError(name)
                path.parent.mkdir(parents=True,exist_ok=True)
                with z.open(item) as src, path.open('xb') as dst:
                    shutil.copyfileobj(src,dst)
    else:
        raise SystemExit('Set SKY_RESOURCES to the Open Sky ZIP or app. See README.md.')

def main():
    if target.is_symlink() or (target.exists() and not (target/'Contents/Resources/Open Sky licence.txt').is_file()):
        raise SystemExit('Please move the existing build/South Downs Open Sky.app aside first.')
    with tempfile.TemporaryDirectory(dir=build) as temp:
        app = Path(temp)/target.name
        contents = app/'Contents'
        res = contents/'Resources'
        (contents/'MacOS').mkdir(parents=True)
        resources(res)
        for f in list((root/'Data').glob('*.metal')) + list((root/'Data').glob('*.h')) + list((root/'Notices').glob('*.txt')):
            shutil.copyfile(f, res/f.name)
        for name in ('Nimbus.bin', 'Nimbus.eddy'):
            shutil.copyfile(build/name, res/name)
        shutil.copyfile(root/'LICENSE',res/'Open Sky licence.txt')
        shutil.copyfile(root/'Info.plist',contents/'Info.plist')
        shutil.copy2(build/'verify/SouthDowns', contents/'MacOS/SouthDowns')
        subprocess.run(['codesign','--force','--sign','-',app],check=True)
        subprocess.run(['codesign','--verify','--deep','--strict',app],check=True)
        previous = Path(temp)/'old.app'
        if target.exists():
            target.rename(previous)
        try:
            app.rename(target)
        except BaseException:
            if previous.exists():
                previous.rename(target)
            raise
    print(target)

if __name__ == '__main__':
    main()
