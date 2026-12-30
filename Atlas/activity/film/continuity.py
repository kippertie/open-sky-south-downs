"""Inspect actual frames and camera data before cutting.

The reduced frames are a screen for pixel or timing jumps. Review flagged
areas in motion. Changes across an intentional cut are excluded.
"""
import argparse
import csv
import itertools
from pathlib import Path

import cv2
import numpy as np


def check(folder, stills=None):
    with (folder / 'frames.csv').open() as fp:
        frames = list(csv.DictReader(fp))
    original = cv2.VideoCapture(str(folder / 'camera.mkv'))
    assert original.isOpened()
    fps = original.get(cv2.CAP_PROP_FPS)
    sizes = {r[0]: round(float(r[12]) * fps) for s in (folder / 'shots.list').read_text().splitlines()
             if (r := s.split()) and not s.startswith('#')}
    assert sum(sizes.values()) == len(frames)
    if stills is not None:
        stills.mkdir(exist_ok=True, parents=True)
    print('Shot,frames,minAGL,maxAGL,meanFourPixelDelta,peak,peakRatio,peakFrame,peakMeanChange,peakClip,repeat')
    for key, rows in itertools.groupby(frames, key=lambda r: r['name']):
        n = sizes.pop(key)
        previous = None
        deltas, heights, means, clips, repeats = [], [], [], [], 0
        for i, row in enumerate(rows):
            assert int(row['frame']) == i and int(row['texture']) and float(row['agl']) > 1.
            assert int(row['page']) >= 0 or not int(row['detail'])
            if not i:
                t0 = float(row['time'])
            assert abs(float(row['time']) - (t0 + i/fps)) <= .00002
            ok, img = original.read()
            if not ok:
                raise ValueError(f'Missing {key} {i}')
            if stills is not None and i in {0, n//2, n-1}:
                ident = 0 if i == 0 else 2 if i == n-1 else 1
                assert cv2.imwrite(str(stills / f'{key}-{ident}.jpg'), img, [cv2.IMWRITE_JPEG_QUALITY, 96])
            reduced = cv2.resize(img, (img.shape[1]//4, img.shape[0]//4), interpolation=cv2.INTER_AREA)
            if previous is not None:
                delta = cv2.absdiff(reduced, previous)
                deltas.append(cv2.mean(delta)[:3])
                repeats += int(not np.any(delta))
            previous = reduced
            means.append(float(row['mean']))
            clips.append(float(row['clip']))
            heights.append(float(row['agl']))
        assert len(heights) == n
        peak = np.mean(deltas, axis=1)
        print(f'{key},{n},{min(heights):.1f},{max(heights):.1f},{np.mean(peak):.3f},'
              f'{max(peak):.3f},{max(peak)/max(.001,np.median(peak)):.2f},{np.argmax(peak)+1},'
              f'{max(abs(np.diff(means))):.3f},{max(clips):.5f},{repeats}', flush=True)
        assert repeats == 0
    assert not sizes and not original.grab()
    original.release()


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('folder', type=Path)
    p.add_argument('--stills', type=Path)
    a = p.parse_args()
    check(a.folder, a.stills)

