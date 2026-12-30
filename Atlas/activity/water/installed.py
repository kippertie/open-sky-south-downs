"""Reconstruct live water assignments and clocked camera targets from a built atlas."""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path

import numpy as np

from fleet_views import archived_arcs, centre, aims
from prepare_fleet import ASSIGNMENT, EXT_HEADER, EXT_MAGIC, archive_stamp, read_routes
from routes import REVERSE


def installed(resources):
    folder = resources / 'Activity'
    reaches = folder / 'WaterRoutes.bin'
    fleet = folder / 'WaterFleet.bin'
    assignments = {}
    if fleet.exists():
        raw = fleet.read_bytes()
        magic, size, count, stamp = EXT_HEADER.unpack_from(raw)
        if (magic != EXT_MAGIC or (count, stamp) != archive_stamp(reaches)
                or len(raw) != EXT_HEADER.size + size * ASSIGNMENT.size):
            raise ValueError('Fleet and reach versions differ')
        for k, model, role, length, beam, speed in ASSIGNMENT.iter_unpack(raw[EXT_HEADER.size:]):
            if k in assignments or not 6 <= model < 30:
                raise ValueError(f'Bad model assignment on route {k}')
            assignments[k] = (role & 255, model, length, beam, speed)
    arcs = archived_arcs(reaches)
    for r in read_routes(reaches, []):
        kind, model, length, beam, speed = assignments.pop(r.key, (r.kind, r.kind, r.length, r.beam, r.speed))
        if kind != r.kind:
            raise ValueError(f'Mismatched role on route {r.key}')
        yield r, model, length, beam, speed, arcs[r.key]
    if assignments:
        raise ValueError('Missing reaches for one or more vessels')


def target(record, fraction=None, seconds=None, epoch=0.):
    """Match scheduledArc, including the float product for dwell distance."""
    r, model, length, beam, speed, arc = record
    if seconds is None:
        span = arc[-1] + float(np.float32(r.idle) * np.float32(speed))
        p = 1. - fraction if r.flags & REVERSE else fraction
        seconds = epoch + ((p * arc[-1] - r.phase * span - epoch * speed) % span) / speed
    else:
        seconds += epoch
    hit = centre(r, arc, speed, seconds)
    if hit is None:
        raise ValueError(f'Route {r.key} has no vessel at {seconds:.3f}')
    pos, forward = hit
    return pos, math.degrees(math.atan2(*forward)), seconds - epoch


def view(record, name, yaw, radius, height, lens=57., absolute=False, fraction=.5,
         seconds=None, lift=0., lead=0., rise=0., day=174, hour=12):
    """View bearings are measured from the camera. All distances are metres."""
    pos, heading, t = target(record, fraction, seconds, epoch=(hour - 12.) * 3600.)
    bearing = math.radians(yaw + (0 if absolute else heading))
    angle = math.radians(heading)
    eye = pos + [-radius * math.sin(bearing), -radius * math.cos(bearing), height]
    aim = pos + [lead * math.sin(angle), lead * math.cos(angle), lift + rise * radius]
    return aims(aim, eye, lens, t, name).replace(' 174 12 V ', f' {day} {hour} V ')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('resources', type=Path)
    parser.add_argument('--inventory', type=Path, help='Input for rigging.cpp')
    parser.add_argument('--views', type=Path, help='JSON list of named shots with route keys and view arguments')
    opt = parser.parse_args()
    boats = {record[0].key: record for record in installed(opt.resources)}
    if opt.inventory:
        with opt.inventory.open('w') as out:
            for r, model, length, beam, speed, _ in boats.values():
                print(f'{r.key} {model} {length:.8f} {beam:.8f} {speed:.8f}', file=out)
    if opt.views:
        for shot in json.loads(opt.views.read_text()):
            print(view(boats[shot.pop('key')], **shot))
    elif not opt.inventory:
        types = json.loads(Path(__file__).with_name('variants.json').read_text())
        for info in types:
            n = sum(m == info['id'] for _, m, *_ in boats.values())
            print(f"{info['key']:25s} {n:5d}")


if __name__ == '__main__':
    main()
