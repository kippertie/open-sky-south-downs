"""Assemble the three minute edition from one or more RGB takes.

Run from a private working folder. The score is an optional separate input.
"""
import argparse
import csv
from fractions import Fraction
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time
import wave

from titles import artwork


HERE = Path(__file__).resolve().parent
TITLE = 'Open Sky - Great Britain'
FPS, LENGTH = 50, 180
VERSIONS = ('film', 'mobile', 'clean')


def probe(path, count=False):
    args = ['ffprobe', '-v', 'error', '-show_streams', '-show_format', '-show_chapters', '-of', 'json']
    if count:
        args += ['-count_frames', '-threads', '6']
    return json.loads(subprocess.check_output([*args, path]))


def locations():
    with (HERE / 'locations.tsv').open() as fp:
        cuts = list(csv.DictReader(fp, delimiter='\t'))
    clock = 0
    for c in cuts:
        assert float(c['start_s']) == clock
        clock = float(c['end_s'])
        assert clock > float(c['start_s']) and float(clock * FPS).is_integer()
    assert clock == LENGTH
    return cuts


def manifest(reels, temp, cuts):
    entries = ['ffconcat version 1.0']
    schedule = []
    for i, reel in enumerate(reels):
        shots = [r.split() for r in (reel / 'shots.list').read_text().splitlines() if r.strip()]
        schedule.extend(shots)
        path = (reel / 'camera.mkv').resolve(strict=True)
        movie = probe(path)
        st, = movie['streams']
        assert (st['width'], st['height'], st['pix_fmt']) == (2560, 1440, 'gbrp')
        assert Fraction(st['avg_frame_rate']) == FPS
        length = sum(float(s[12]) for s in shots)
        assert abs(float(movie['format']['duration']) - length) < .0001
        with (reel / 'frames.csv').open() as fp:
            metrics = list(csv.DictReader(fp))
        assert [(r['name'], int(r['frame'])) for r in metrics] == [
            (s[0], j) for s in shots for j in range(round(float(s[12]) * FPS))]
        assert all(int(r['texture']) and float(r['agl']) > 1. and
                   (int(r['page']) >= 0 or not int(r['detail'])) for r in metrics)
        name = f'camera{i}.mkv'
        (temp / name).symlink_to(path)
        entries.extend([f'file {name}', f'duration {length:.3f}'])
    assert len(schedule) == len(cuts)
    assert schedule == [s.split() for s in (HERE / 'britain.list').read_text().splitlines() if s.strip()]
    for shot, c in zip(schedule, cuts):
        assert shot[0] == c['shot'] and float(shot[12]) == float(c['end_s']) - float(c['start_s'])
    (temp / 'cut.ffconcat').write_text('\n'.join(entries) + '\n')
    (temp / 'titles.ass').write_text(artwork(), encoding='utf8')


def metadata(temp, cuts, version, scored):
    comment = 'Simulator footage from Open Sky Atlas 280711 for Mac. Private preview. '
    comment += 'Original instrumental score.' if scored else 'Silent.'
    credit = ('Based on Open Sky · South Downs by John Marchant. Non-commercial use. '
              'Map features © OpenStreetMap contributors, https://www.openstreetmap.org/copyright. '
              'Contains OS data © Crown copyright and database right 2026. See accompanying credits.')
    text = [';FFMETADATA1', 'title=Open Sky – Great Britain', 'artist=Open Sky Atlas',
            'date=2026', f'copyright={credit}', f'comment={comment}']
    for c in cuts:
        text.extend(['', '[CHAPTER]', 'TIMEBASE=1/1000',
                     f'START={round(float(c["start_s"])*1000)}',
                     f'END={round(float(c["end_s"])*1000)}', f'title={c["title"]}'])
    name = f'{version}.txt'
    (temp / name).write_text('\n'.join(text) + '\n', encoding='utf8')
    return name


def verify(path, cuts, version, scored):
    movie = probe(path, count=True)
    chapters = movie['chapters']
    assert len(chapters) == len(cuts)
    for r, c in zip(chapters, cuts):
        assert r['tags']['title'] == c['title']
        for key in ('start', 'end'):
            assert abs(float(c[key + '_s']) - float(r[key + '_time'])) < .0001
    video, = [s for s in movie['streams'] if s['codec_type'] == 'video']
    assert int(video['nb_read_frames']) == int(video['nb_frames']) == FPS * LENGTH
    assert video['codec_name'] == 'h264' and video['pix_fmt'] == 'yuv420p'
    assert video['color_space'] == video['color_transfer'] == video['color_primaries'] == 'bt709'
    dimensions = {'mobile': (1280, 720), 'portrait': (1080, 1920)}
    assert (video['width'], video['height']) == dimensions.get(version, (2560, 1440))
    assert Fraction(video['r_frame_rate']) == Fraction(video['avg_frame_rate']) == FPS
    assert float(video['start_time']) == 0. and float(video['duration']) == LENGTH
    assert abs(float(movie['format']['duration']) - LENGTH) < .001
    assert '280711' in movie['format']['tags']['comment']
    with path.open('rb') as fp:
        assert b'moov' in fp.read(256)
    audio = [s for s in movie['streams'] if s['codec_type'] == 'audio']
    if scored:
        a, = audio
        assert a['codec_name'] == 'aac' and a['channels'] == 2 and a['sample_rate'] == '48000'
        assert abs(float(a['start_time'])) < .001 and abs(float(a['duration']) - LENGTH) < .001
    else:
        assert not audio
    print(time.strftime('%H:%M:%S'), 'Verified', path.name, path.stat().st_size, 'bytes,',
          video['nb_read_frames'], 'frames,', len(chapters), 'chapters,', len(audio), 'audio tracks', flush=True)


def encode(destination, temp, cuts, version, score, verify_only=False):
    small = version == 'mobile'
    clean = version == 'clean'
    out = destination / (TITLE + ('' if version == 'film' else ' ' + version) + '.mp4')
    scored = bool(score) and not clean
    if verify_only:
        verify(out, cuts, version, scored)
        return
    if out.exists():
        raise FileExistsError(out)
    name = metadata(temp, cuts, version, scored)
    partial = temp / out.name
    args = ['ffmpeg', '-n', '-nostdin', '-v', 'error', '-xerror', '-threads', '6',
            '-f', 'concat', '-safe', '0', '-i', 'cut.ffconcat', '-f', 'ffmetadata', '-i', name]
    if scored:
        args.extend(['-i', str(score)])
    args.extend(['-map', '0:v:0', '-map_metadata', '1', '-map_chapters', '1'])
    if scored:
        args.extend(['-map', '2:a:0', '-af', 'volume=4.15dB', '-c:a', 'aac',
                     '-b:a', '160k' if small else '256k', '-ar', '48000'])
    else:
        args.append('-an')
    filters = ['scale=in_range=full:out_range=tv:out_color_matrix=bt709:flags=lanczos']
    if not clean:
        filters.extend(['format=yuv444p', 'ass=titles.ass'])
    if small:
        filters.append('scale=1280:720:flags=lanczos')
    filters.append('format=yuv420p')
    if not clean:
        filters.extend(['fade=t=in:st=0:d=0.34', 'fade=t=out:st=178.24:d=1.66'])
    filters.append('setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv')
    frames = ','.join(c['start_s'] for c in cuts)
    args.extend(['-vf', ','.join(filters), '-filter_threads', '5', '-c:v', 'libx264',
                 '-profile:v', 'high', '-x264-params', 'colorprim=bt709:transfer=bt709:colormatrix=bt709', '-threads', '12', '-preset', 'medium',
                 '-crf', '21' if small else '16' if clean else '16', '-g', '100',
                 '-force_key_frames', frames, '-color_primaries', 'bt709', '-color_trc', 'bt709',
                 '-colorspace', 'bt709', '-movflags', '+faststart', '-fps_mode', 'passthrough'])
    if small:
        args.extend(['-maxrate', '5800k', '-bufsize', '9200k'])
    print(time.strftime('%H:%M:%S'), 'Encoding', out.name, flush=True)
    subprocess.run([*args, partial], cwd=temp, check=True)
    verify(partial, cuts, version, scored)
    partial.rename(out)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('destination', type=Path)
    p.add_argument('reels', nargs='*', type=Path)
    p.add_argument('--versions', nargs='+', choices=VERSIONS, default=VERSIONS)
    p.add_argument('--score', type=Path)
    p.add_argument('--verify-only', action='store_true')
    args = p.parse_args()
    folder = args.destination.resolve()
    folder.mkdir(exist_ok=True, parents=True)
    cuts = locations()
    score = args.score.resolve(strict=True) if args.score else None
    if score:
        with wave.open(str(score), 'rb') as f:
            assert (f.getnchannels(), f.getframerate(), f.getnframes()) == (2, 48000, LENGTH * 48000)
    if not args.verify_only:
        if not args.reels:
            p.error('A take folder or ordered set of reels is required')
        if shutil.disk_usage(folder).free < 5 * 10**9:
            raise IOError('Leave space for video encoding')
    with tempfile.TemporaryDirectory(prefix='.atlas-film-', dir=folder) as work:
        temp = Path(work)
        if not args.verify_only:
            manifest(args.reels, temp, cuts)
        for version in args.versions:
            encode(folder, temp, cuts, version, score, args.verify_only)


if __name__ == '__main__':
    main()

