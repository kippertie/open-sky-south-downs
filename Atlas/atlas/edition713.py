"""Make a 280713 application and an offline 280709 recovery archive.

Use the exact signed 280709 app and a fresh destination on the same APFS
volume. The app keeps the existing national scenery and adds the Activity
layer, planner relief and the two aircraft portraits. The revised runtime,
shader files and notices are listed individually in the recovery archive.
"""
import argparse
import hashlib
import json
from pathlib import Path
import plistlib
import shutil
import subprocess
import tempfile

from airspace.audit import check
from sky.Tools import Bundle
from .archive import pack
from .edition710 import OTHER, REPLACED as ACTIVITY_REPLACEMENTS, data, digest, identity

BASE = 280709
TARGET = 280713
BASE_RESOURCES = 25885
REPLACED = ACTIVITY_REPLACEMENTS | {'Resources/TreeLab.metal'}
ADDED = {'Resources/' + name for name in Bundle.TOURING_ART}

README = """Open Sky Atlas   /   Great Britain edition 280713

This archive works with the complete 280709 Mac installation. Keep the
original download or backup. Both builds use the same national scenery.

1. Extract this ZIP and put the resulting folder beside Open Sky Atlas.app
   from build 280709. Use the actual app and a folder you can write to.
   Keep at least 3 GB free on APFS after extraction. Other filesystems may
   need space for another full application, about 237 GB.
2. Open Restore Touring.command. No connection is needed. The checks read
   the complete old and new copies. Allow time for two full scenery scans.
3. When finished, open Open Sky Atlas 280713.app. Your original stays in
   place. The two versions share preferences.

Atlas has a local signature and is not notarised. Use only a source you
trust. The installer checks the edition and keeps any existing copy. A
failed installation reports the location of the incomplete copy.

This is a simulation. It is unsuitable for navigation or flight planning.
Open Sky · South Downs by John Marchant. Non-commercial use. See the licence
in this folder and the credits in Files/Contents/Resources.
"""


def independent(output, *apps):
    destination = output.resolve()
    for app in apps:
        existing = app.resolve()
        if destination == existing or existing in destination.parents:
            raise ValueError('Choose a destination outside the existing applications')


def changed(source, target):
    first, second = data(source), data(target)
    activity = Bundle.activity_files(target/'Contents/Resources/Activity')
    added = ADDED | {'Resources/Activity/' + item.name for item in activity}
    if len(first) != BASE_RESOURCES or first.keys() & added:
        raise ValueError('Unexpected 280709 resource inventory')
    if second.keys() != first.keys() | added:
        unexpected = sorted(second.keys() ^ (first.keys() | added))
        raise ValueError('Unexpected 280713 resource inventory: ' + ', '.join(unexpected[:10]))
    diff = {name for name in first if first[name] != second[name]}
    if diff != REPLACED:
        raise ValueError('Unexpected replaced resources: ' + ', '.join(sorted(diff ^ REPLACED)))
    changes = sorted(added | diff | OTHER)
    for name in changes:
        path = target/'Contents'/name
        if path.is_symlink() or not path.is_file():
            raise ValueError('Missing or invalid update file ' + name)
        if name in second:
            with path.open('rb') as stream:
                if hashlib.file_digest(stream, 'sha256').digest() != second[name]['hash2']:
                    raise ValueError('Signed resource changed on disk: ' + name)
    Bundle.stamp(len(first)-len(diff), 'unchanged resources,', len(changes), 'update files')
    return changes


def installer(folder, target, changes, base_identity, target_identity):
    folder.mkdir()
    sums = []
    for name in changes:
        original = target/'Contents'/name
        destination = folder/'Files/Contents'/name
        destination.parent.mkdir(parents=True, exist_ok=True)
        Bundle.copy(original, destination)
        destination.chmod(0o755 if name == 'MacOS/SouthDowns' else 0o644)
        sums.append(digest(destination)+'  '+destination.relative_to(folder).as_posix())
    template = Path(__file__).with_name('restore-touring.sh').read_text()
    values = {'BASE': base_identity, 'TARGET': target_identity, 'COUNT': str(len(sums)), 'SUMS': '\n'.join(sums)}
    for name, value in values.items():
        placeholder = '@'+name+'@'
        if template.count(placeholder) != 1:
            raise ValueError('Missing or duplicate installer field ' + name)
        template = template.replace(placeholder, value)
    script = folder/'Restore Touring.command'
    script.write_text(template)
    script.chmod(0o755)
    subprocess.run(['/bin/bash', '-n', script], check=True)
    (folder/'Read me.txt').write_text(README)
    for label in ('Open Sky licence.txt', 'Motion credits.txt', 'Regional credits.txt', 'Rights of way.txt'):
        shutil.copyfile(target/'Contents/Resources'/label, folder/label)


def recovery(source, target, output):
    independent(output, source, target)
    checksum = output.with_suffix('.sha256')
    independent(checksum, source, target)
    for path in (output, checksum):
        if path.exists() or path.is_symlink():
            raise FileExistsError(path)
    base_identity = identity(source, BASE)
    target_identity = identity(target, TARGET)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix='.recovery-') as temporary:
        folder = Path(temporary)/'Open Sky Atlas Touring 280713'
        installer(folder, target, changed(source, target), base_identity, target_identity)
        sha = pack(folder, output, reserve=2_000_000_000, limit=900_000_000)
    with checksum.open('x') as stream:
        stream.write(sha+'  '+output.name+'\n')


def build(source, target, binary, activity):
    from .delivery import verified

    independent(target, source)
    if target.parent.exists() or target.parent.is_symlink():
        raise FileExistsError(target.parent)
    info = plistlib.loads((Bundle.root/'Info.plist').read_bytes())
    if info['CFBundleVersion'] != str(TARGET):
        raise ValueError('Update the source Info.plist to build 280713 first')
    identity(source, BASE)
    if shutil.disk_usage(source).free < 5_000_000_000:
        raise OSError('Leave at least 5 GB for the new activity layer and recovery archive')
    if not binary.is_file() or binary.is_symlink():
        raise ValueError('Missing executable')
    verified()
    executable_hash = digest(binary)
    Bundle.stamp('Executable', executable_hash)
    resources = source/'Contents/Resources'
    size = Bundle.install(resources, target, binary, activity=activity, require_clone=True)
    code = identity(target, TARGET)
    check(target)
    changed(source, target)
    details = dict(build=TARGET, signature='ad hoc', bytes=size, cdhash=code, executable_input=executable_hash)
    with (target.parent/'app.json').open('x') as stream:
        stream.write(json.dumps(details, indent=2) + '\n')


def main():
    if not __debug__:
        raise RuntimeError('Use Python with assertions enabled')
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source', type=Path)
    parser.add_argument('destination', type=Path, help='New edition directory')
    parser.add_argument('--binary', type=Path, default=Bundle.root/'build/verify/SouthDowns')
    parser.add_argument('--activity', type=Path)
    parser.add_argument('--recovery', type=Path)
    args = parser.parse_args()
    app = args.destination/'Open Sky Atlas.app'
    if args.activity:
        build(args.source, app, args.binary, args.activity)
    elif args.recovery:
        identity(args.source, BASE)
        identity(app, TARGET)
        Bundle.signatures(app)
    else:
        parser.error('Set --activity for a new build or --recovery to package an existing one')
    if args.recovery:
        recovery(args.source, app, args.recovery)


if __name__ == '__main__':
    main()
