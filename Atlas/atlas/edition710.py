"""Make a private 280710 application and an offline recovery archive.

The source is the exact signed 280709 app. The target must be a fresh
folder on the same APFS volume. Unchanged files stay independent through
copy on write. The external Activity layer must match the build manifest.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import tempfile

from airspace.audit import check
from sky.Tools import Bundle
from .archive import pack

BASE_ID = 'b060fdb5efe0ccbc02536182015f803b02f7dd0a'
BUNDLE_ID = 'uk.southdowns.treelab.opensky.atlas'
REPLACED = {'Resources/' + k for k in ('Data-licences.txt', 'Lasham XC.txt', 'Slope.metal', 'Elements.h')}
OTHER = {'MacOS/SouthDowns', 'Info.plist', '_CodeSignature/CodeResources'}
README = """Open Sky Atlas   /   Private activity preview 280710

This archive works with the complete 280709 Mac installation. Keep the
original download or backup. Both builds use the same national scenery.

1. Extract this ZIP and put the resulting folder beside Open Sky Atlas.app
   from build 280709. Use the actual app and a folder you can write to.
   Keep at least 3 GB free on APFS after extraction. Other filesystems may
   need space for another full application, about 237 GB.
2. Open Restore Activity.command. No connection is needed. The checks read
   the complete old and new copies. Allow time for two full scenery scans.
3. When finished, open Open Sky Atlas 280710.app. Your original stays in
   place. The two versions share preferences.

Atlas has a local signature and is not notarised. Use only a source you
trust. The installer checks the edition and refuses to replace an existing
copy. A failed installation reports the location of the incomplete copy.

This is a simulation. It is unsuitable for navigation or flight planning.
Open Sky · South Downs by John Marchant. Non-commercial use. See the licence
in this folder and the credits in Files/Contents/Resources.
"""


def identity(app, build):
    if app.is_symlink() or not app.is_dir():
        raise ValueError('An actual application folder is required')
    info = plistlib.loads((app/'Contents/Info.plist').read_bytes())
    assert info['CFBundleVersion'] == str(build) and info['CFBundleIdentifier'] == BUNDLE_ID
    text = subprocess.check_output(['/usr/bin/codesign', '-dvvv', app],
                                   text=True, stderr=subprocess.STDOUT)
    result = re.search(r'^CDHash=([a-f0-9]{40})$', text, re.M).group(1)
    if build == 280709 and result != BASE_ID:
        raise ValueError('Different 280709 app')
    return result


def data(app):
    return plistlib.loads((app/'Contents/_CodeSignature/CodeResources').read_bytes())['files2']


def changed(source, target):
    first, second = data(source), data(target)
    added = {'Resources/Activity/' + p.name for p in
             Bundle.activity_files(target/'Contents/Resources/Activity')}
    assert len(first) == 25885 and set(second) == set(first) | added
    diff = {a for a in first if first[a] != second[a]}
    assert diff == REPLACED, sorted(diff)
    for k in first.keys()-diff:
        assert first[k]['hash2'] == second[k]['hash2']
    changes = sorted(added | diff | OTHER)
    for part in changes:
        p = target/'Contents'/part
        assert not p.is_symlink() and p.is_file()
        if part in second:
            with p.open('rb') as f:
                assert hashlib.file_digest(f, 'sha256').digest() == second[part]['hash2']
    Bundle.stamp(len(first)-len(diff), 'unchanged resources,', len(changes), 'update files')
    return changes


def digest(path):
    with path.open('rb') as fp:
        return hashlib.file_digest(fp, 'sha256').hexdigest()


def installer(folder, source, target, changes):
    folder.mkdir()
    sums = []
    for name in changes:
        original = target/'Contents'/name
        dst = folder/'Files/Contents'/name
        dst.parent.mkdir(parents=True, exist_ok=True)
        Bundle.copy(original, dst)
        dst.chmod(0o755 if name == 'MacOS/SouthDowns' else 0o644)
        sums.append(digest(dst)+'  '+dst.relative_to(folder).as_posix())
    template = Path(__file__).with_name('restore-activity.sh').read_text()
    for k, v in [('BASE', identity(source, 280709)), ('TARGET', identity(target, 280710)),
                 ('COUNT', str(len(sums))), ('SUMS', '\n'.join(sums))]:
        assert template.count('@' + k + '@') == 1
        template = template.replace('@' + k + '@', v)
    script = folder/'Restore Activity.command'
    script.write_text(template)
    script.chmod(0o755)
    subprocess.run(['/bin/bash', '-n', script], check=True)
    (folder/'Read me.txt').write_text(README)
    shutil.copyfile(target/'Contents/Resources/Open Sky licence.txt', folder/'Open Sky licence.txt')
    for label in ('Motion credits.txt', 'Regional credits.txt', 'Rights of way.txt'):
        shutil.copyfile(target/'Contents/Resources'/label, folder/label)


def recovery(source, target, output):
    output.parent.mkdir(parents=True, exist_ok=True)
    if output.exists() or output.with_suffix('.sha256').exists():
        raise FileExistsError(output)
    with tempfile.TemporaryDirectory(dir=output.parent, prefix='.recovery-') as tmp:
        folder = Path(tmp)/'Open Sky Atlas Activity 280710'
        installer(folder, source, target, changed(source, target))
        sha = pack(folder, output, reserve=2_000_000_000, limit=900_000_000)
    output.with_suffix('.sha256').write_text(sha+'  '+output.name+'\n')


def build(source, target, binary, activity):
    from .delivery import verified
    verified()
    identity(source, 280709)
    resources = source/'Contents/Resources'
    if target.parent.exists():
        raise FileExistsError(target.parent)
    if shutil.disk_usage(source).free < 5_000_000_000:
        raise OSError('Leave space for the new layer')
    # Pin every unaltered input to the previously signed scenery. Verify the
    # new signature over every file in Bundle.install, then compare seals.
    if not binary.is_file() or binary.is_symlink():
        raise ValueError('Missing executable')
    Bundle.stamp('Executable', digest(binary))
    size = Bundle.install(resources, target, binary, activity=activity, require_clone=True)
    code = identity(target, 280710)
    check(target)
    changed(source, target)
    details = dict(build=280710, signature='ad hoc', bytes=size, cdhash=code,
                   executable_input=digest(binary))
    (target.parent/'app.json').write_text(json.dumps(details, indent=2) + '\n')


def main():
    if not __debug__:
        raise RuntimeError('Use Python with assertions enabled')
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('source', type=Path)
    p.add_argument('destination', type=Path, help='New edition directory')
    p.add_argument('--binary', type=Path, default=Bundle.root/'build/verify/SouthDowns')
    p.add_argument('--activity', type=Path)
    p.add_argument('--recovery', type=Path)
    args = p.parse_args()
    app = args.destination/'Open Sky Atlas.app'
    if args.activity:
        build(args.source, app, args.binary, args.activity)
    elif args.recovery:
        identity(args.source, 280709)
        identity(app, 280710)
        Bundle.signatures(app)
    else:
        p.error('Set --activity for a new build or --recovery to package an existing one')
    if args.recovery:
        recovery(args.source, app, args.recovery)


if __name__ == '__main__':
    main()

