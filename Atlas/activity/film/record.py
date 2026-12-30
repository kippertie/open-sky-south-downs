"""Standalone offline capture. Run after make -C sky field-film."""
import argparse
import csv
from pathlib import Path
import os
import plistlib
import re
import shutil
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
sky = root / 'sky'


def record(args):
    rows = [r.split() for r in args.list.read_text().splitlines() if r.strip() and not r.startswith('#')]
    if args.takes:
        keys = args.takes.split(',')
        by_name = {row[0]: row for row in rows}
        rows = [by_name[k] for k in keys]
    if not rows or len(set(r[0] for r in rows)) != len(rows):
        raise ValueError('Shot names must be unique')
    expected = []
    for row in rows:
        assert len(row) == (29 if row[9] == 'F' else 25) and re.fullmatch(r'[a-zA-Z0-9_-]+', row[0]), row
        frames = round(float(row[12]) * args.fps)
        assert abs(frames - args.fps * float(row[12])) < .0001
        numbers = range(0, frames, args.stride) if args.stride else [0, frames // 2, frames - 1]
        expected.extend((row[0], k) for k in numbers)
    print('Recording', len(rows), 'shots', len(expected), 'frames', args.width, 'wide', args.taps, 'samples', flush=True)
    path = args.dest.resolve()
    path.mkdir(exist_ok=False, parents=True)
    resources = args.resources.resolve(strict=True)
    manifest = path / 'shots.list'
    manifest.write_text(''.join(' '.join(row) + '\n' for row in rows))
    report = path / 'frames.csv'
    W = args.width
    H = round(W * 16 / 9) if args.portrait else W * 9 // 16
    if args.portrait and H * 9 != W * 16:
        raise ValueError("Use a multiple of 9 for the phone sensor, e.g. 1080")
    if W%2 or H%2:
        raise ValueError("Use even pixel dimensions")
    output = path / 'camera.mkv'
    with tempfile.TemporaryDirectory(prefix='AtlasFilm-') as tmp:
        contents = Path(tmp) / 'Field Film.app/Contents'
        (contents / 'MacOS').mkdir(parents=True)
        exe = contents / 'MacOS/FieldFilm'
        shutil.copy(args.executable or sky / 'build/FieldFilm', exe)
        (contents / 'Resources').symlink_to(resources, target_is_directory=True)
        app = plistlib.loads((sky / 'Info.plist').read_bytes())
        app.update(CFBundleIdentifier='uk.southdowns.treelab.opensky.film', CFBundleExecutable='FieldFilm',
                   CFBundleDisplayName='Open Sky Atlas')
        (contents / 'Info.plist').write_bytes(plistlib.dumps(app))
        settings = ['-c:v', 'libx264rgb', '-pix_fmt', 'bgr0', '-preset', 'veryfast', '-crf', '0', '-g', str(args.fps)]
        if args.mezzanine:
            settings[settings.index('-crf') + 1] = '6'
        if args.negative:
            # Preserve chroma for fine text without several uncompressed frames
            # of storage per second. Decode to RGB only for the finishing pass.
            settings = ['-vf','scale=out_color_matrix=bt709,format=yuv444p','-colorspace','bt709',
                        '-c:v','libx264','-preset','veryfast','-crf','11','-g',str(args.fps)]
        if args.preview:
            settings = ['-vf', 'scale=out_color_matrix=bt709,format=yuv420p', '-colorspace', 'bt709',
                        '-c:v', 'libx264', '-preset', 'veryfast', '-crf', '14', '-g', str(args.fps)]
        cmd = ['ffmpeg', '-hide_banner', '-loglevel', 'error', '-nostdin', '-n',
               '-f', 'rawvideo', '-s', f'{W}x{H}', '-framerate', str(args.fps), '-pixel_format', 'bgra',
               '-i', 'pipe:0', '-an', *settings, '-threads', '6', '-filter_threads', '3', output]
        encoder = subprocess.Popen(cmd, stdin=subprocess.PIPE, bufsize=0)
        try:
            fd = encoder.stdin.fileno()
            proc = subprocess.run([exe, resources, manifest, report, str(fd), str(W), str(args.fps),
                                   str(args.stride), str(args.taps), str(H)], pass_fds=[fd])
        finally:
            encoder.stdin.close()
            encoder.wait()
        proc.check_returncode()
        if encoder.returncode:
            raise RuntimeError('Video encoding error')
    with report.open() as file:
        stats = list(csv.DictReader(file))
    assert [(s['name'], int(s['frame'])) for s in stats] == expected
    count = subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-count_packets',
                                     '-show_entries', 'stream=nb_read_packets', '-of', 'csv=p=0', output])
    assert int(count) == len(expected)
    if args.stride == 1:
        assert all(int(s['texture']) and float(s['agl']) > 1 for s in stats)
        assert all(int(s['page']) >= 0 or int(s['detail']) == 0 for s in stats)
    print('Checked', len(stats), 'frames', output.stat().st_size, 'bytes.', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('resources', type=Path)
    parser.add_argument('list', type=Path)
    parser.add_argument('dest', type=Path)
    parser.add_argument('--executable', type=Path, help="Recording application matching the chosen shaders")
    parser.add_argument('--takes', help='Comma-separated shot names')
    parser.add_argument('--width', type=int, default=2560)
    parser.add_argument('--portrait', action='store_true', help='Extend the camera vertically with the horizontal field held fixed')
    parser.add_argument('--fps', type=int, default=50)
    parser.add_argument('--taps', type=int, default=3)
    parser.add_argument('--stride', type=int, default=1, help='0 records the first, middle and last frames')
    parser.add_argument('--mezzanine', action='store_true', help='Fine RGB intermediate for long cuts on external storage')
    parser.add_argument('--negative', action='store_true', help='Compact 4:4:4 intermediate for dual-format recording')
    parser.add_argument('--preview', action='store_true')
    record(parser.parse_args())
