"""Wheel motion test using the simulator's actual stock and studio renderer."""
from pathlib import Path
import argparse
import subprocess

import numpy as np
from PIL import Image

STYLES = (4, 2, 3, 27, 43, 8, 39, 10)
# Velocity passed to anti-aliasing and the independent mechanical motion.
STATES = dict(raw=(0, 26), roll=(26, 26), slow=(2, 2), stop=(0, 0))
COUNT = 13


def capture(engine, directory):
    directory.mkdir(exist_ok=True, parents=True)
    shots = directory / 'roll.txt'
    with shots.open('w') as file:
        for style in STYLES:
            for kind, (control, speed) in STATES.items():
                for frame in range(COUNT):
                    progress = speed * frame / 30 + .12
                    print(f'wheel-{style}-{kind}-{frame}', 'rolling', style, style * 342 + 987,
                          progress, 0, 177, 0, control, 3, -90, 3, .82, 3, file=file)
    subprocess.run([engine, 'sky/Tests/Exhibit.metal', shots, directory,
                    '608', '8', '96'], check=True)


def change(directory, style, kind):
    frames = []
    for frame in range(COUNT):
        with Image.open(directory / f'wheel-{style}-{kind}-{frame}.webp') as im:
            frames.append(np.asarray(im.convert('L'), dtype=np.float32))
    return np.sqrt(np.mean(np.diff(frames, axis=0) ** 2, axis=0))


def check(directory):
    ratios = []
    print('Body, pixels, raw RMS, filtered RMS, slow RMS, stop RMS, ratio')
    for style in STYLES:
        raw, filtered, slow, stop = [change(directory, style, state) for state in STATES]
        # Derive one mask independently of the treatment. This also
        # retains wheels with a period close to one sampled frame.
        y, _ = np.ogrid[:raw.shape[0], :raw.shape[1]]
        mask = ((raw + slow) > 8.) & (y > 214)
        values = [float(np.sqrt(np.mean(m[mask] ** 2))) for m in (raw, filtered, slow, stop)]
        ratio = values[1] / values[0]
        print(style, int(mask.sum()), *(round(v, 3) for v in values), round(ratio, 4))
        if not (mask.sum() > 500 and values[3] < .25 and values[2] > 10 and 0 < ratio < .8):
            raise RuntimeError(f'Check wheel exposure on body {style}')
        ratios.append(ratio)
    print('Median remaining', round(float(np.median(ratios)), 4))


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--render', type=Path, help='Path to Exhibit. Omit to check existing images.')
    args = p.parse_args()
    if args.render:
        capture(args.render, args.output)
    check(args.output)
