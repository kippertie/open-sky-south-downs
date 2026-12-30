#!/usr/bin/env python3
"""Privacy-filter and bake historical GB ADS-B flow statistics for Open Sky Atlas."""

import argparse
from collections import Counter, defaultdict
from dataclasses import dataclass
from datetime import date
import gzip
import hashlib
import json
import math
from pathlib import Path
import struct

from sample import (ALT_EDGES, BAND, EAST, GRID, HEAVY, JET, LIGHT_HIGH, LIGHT_LOW,
                    NORTH, SAMPLE, SOUTH, TURBOPROP, WEST, runway_ends)

MAGIC = b'OSAAIR02'
ENTRY = struct.Struct('<9f8fI4B')
FLOW, APPROACH = range(2)
ROLE_NAMES = ('high-wing light aircraft', 'low-wing light aircraft', 'regional turboprops',
              'jets', 'widebody jets')


@dataclass
class Corridor:
    x: float
    y: float
    altitude: float
    bearing: float
    speed: float
    rise: float
    half_length: float
    spread: float
    mix: float
    rates: list
    stream: int
    role: int
    mode: int = FLOW
    end: int = 0

    def pack(self):
        return ENTRY.pack(self.x, self.y, self.altitude, self.bearing, self.speed, self.rise,
                          self.half_length, self.spread, self.mix, *self.rates,
                          self.stream, self.role, self.mode, self.end, 0)


def sum_rows(rows):
    return list(map(sum, zip(*rows)))


def volume(rows):
    return sum(r[0] for r in rows)


def reliable(rows):
    # A per aircraft/day contribution can vote in more than one time band.
    # Require repeated evidence on three calendar dates as well as multiple
    # aircraft/day contributions. Rare individual tracks never reach runtime.
    return len(rows) >= 3 and volume(rows) >= 30 and sum(sum(r[16:24]) for r in rows) >= 18


def quanta(x, step):
    return step * round(x/step)


def generic(flows):
    expanded = defaultdict(list)
    for key, rows in sorted(flows.items()):
        i, j, role, level, direction = key
        # Under 3,000 m in sparser regions let adjacent direction bins pool,
        # while limiting pooling to physically compatible airframe/height bands.
        expanded[i, j, role, level, direction//2].append((key, rows))
    for family, members in sorted(expanded.items()):
        strong = [(key, rows) for key, rows in members if reliable(list(rows.values()))]
        if strong:
            yield from ((key, list(rows.values())) for key, rows in strong)
            continue
        merged = defaultdict(list)
        for key, rows in members:
            for day, data in rows.items():
                merged[day].append(data)
        rows = [sum_rows(data) for data in merged.values()]
        if reliable(rows):
            yield ((*family[:4], 2*family[-1]), rows)


def through_routes(flows, days, ends):
    result = []
    for key, rows in generic(flows):
        _, _, role, level, _ = key
        n, x, y, z, speed, rise, u, v, *time = sum_rows(rows)
        support = time[8:]
        speeds = ((28, 75), (30, 106), (64, 156), (75, 265), (80, 281))
        mean_speed = min(speeds[role][1], max(speeds[role][0], quanta(speed/n, 2)))
        h = math.radians(quanta(math.degrees(math.atan2(u, v)), 3))
        light = role in (LIGHT_HIGH, LIGHT_LOW)
        # Use a rounded, representative centre rather than the start or
        # the end of any observation. A new route is generated per event.
        x, y, z = quanta(x/n, 2400), quanta(y/n, 2400), quanta(z/n, 100)
        if role >= JET and level == 0:
            # The mixed traffic cell cannot resolve low airliner finals.
            # Only the runway-aligned layer below reconstructs this phase.
            continue
        if light:
            half, width = 32000, 5500
        elif level <= 1:
            # Retain lower commercial vectors only beside airfields capable
            # of this traffic. Keep the same sector scale as the observation.
            if not any((x-tx)**2+(y-ty)**2 < 24000**2 for tx, ty, _, _ in ends.values()):
                continue
            half, width = 11600, 1900
        elif level <= 3:
            half, width = (24400 if level == 2 else 33000), 4400
        else:
            half, width = (44000 if role == TURBOPROP else 52200), 9400
        z = max(250, z)
        mean_rise = quanta(rise/n, .5)
        mean_rise = min(2.5, max(-2.5, mean_rise)) if light else min(8., max(-8., mean_rise))
        # Aircraft-seconds/day / segment residence time gives hourly flow.
        # Require support in the band or its neighbours even when the full
        # cell was well observed. Spread viable observations within that hour.
        rate = [quanta(t*SAMPLE*mean_speed/(days*3*2*half), .025)
                if support[k]+support[(k-1)%8]+support[(k+1)%8] >= 12 else 0.
                for k, t in enumerate(time[:8])]
        if max(rate) < (.075 if light else .10):
            continue
        result.append(Corridor(x, y, z, h, mean_speed, mean_rise, half, width, 0., rate,
                               len(result)+1, role))
    return result


def reciprocal(ends):
    remaining = set(ends)
    for name, (x, y, _, angle) in sorted(ends.items()):
        if name not in remaining:
            continue
        remaining.remove(name)
        options = []
        u, v = math.sin(angle), math.cos(angle)
        for other in sorted(remaining):
            if other.split('-')[0] != name.split('-')[0]:
                continue
            fx, fy, _, h = ends[other]
            along, across = (fx-x)*u+(fy-y)*v, abs((fx-x)*v-(fy-y)*u)
            if 980 < along < 5200 and across < 38 and math.cos(angle-h) < -.998:
                options.append((across, other))
        if options:
            other = min(options)[1]
            remaining.remove(other)
            yield name, other
        else:
            yield (name,)


def parallel_groups(ends):
    """Cluster nearby parallel thresholds whose observation gates overlap."""
    clusters = defaultdict(list)
    for pair in reciprocal(ends):
        clusters[pair[0].split('-')[0]].append(pair)
    for airport in sorted(clusters):
        pairs = clusters[airport]

        def length(pair):
            if len(pair) != 2:
                return 0.
            x, y, _, _ = ends[pair[0]]
            tx, ty, _, _ = ends[pair[1]]
            return math.hypot(tx-x, ty-y)

        # A close parallel strip shares the measured airport stream. Take
        # the longest public runway as its visible path and count a single
        # gate so that a pass crossing both envelopes adds no extra actor.
        families = []
        for pair in sorted(pairs, key=lambda p: (-length(p), p)):
            x, y, _, angle = ends[pair[0]]
            u, v = math.sin(angle), math.cos(angle)
            for family in families:
                px, py, _, heading = ends[family[0][0]]
                across = abs((px-x)*v-(py-y)*u)
                if abs(math.cos(angle-heading))>.987 and across<920. and math.hypot(px-x, py-y)<5200.:
                    family.append(pair)
                    break
            else:
                families.append([pair])
        yield from families


def approaches(arrivals, ends, days, first):
    result = []
    verified = defaultdict(int)
    for family in parallel_groups(ends):
        group = family[0]
        by_end = {}
        for name in group:
            _, _, _, heading = ends[name]
            observation = defaultdict(list)
            for end in (e for pair in family for e in pair):
                if math.cos(heading-ends[end][3])<.985:
                    continue
                for day, data in arrivals.get(end, {}).items():
                    observation[day].append(sum_rows(data))
            by_end[name] = {}
            for day, candidates in sorted(observation.items()):
                lead = max(candidates, key=lambda a:a[0])
                bands = list(map(max, zip(*(a[4:] for a in candidates))))
                n = sum(bands)
                by_end[name][day] = [n, *(k*n/lead[0] for k in lead[1:4]), *bands]
        selected = [name for name in group if volume(by_end[name].values()) >= 22]
        # One familiar runway geometry can be supported by samples on three
        # calendar days, even when easterlies were sampled on only one day.
        # Require repeated detections for a direction to become available.
        if not selected or len(set().union(*(by_end[name] for name in group))) < 3:
            continue
        all_rows = [row for name in selected for row in by_end[name].values()]
        n, metres_per_second, heavy, prop, *counts = sum_rows(all_rows)
        rates = [quanta(count/(3*days), .05) if count >= 10 else 0. for count in counts]
        if max(rates) < .6:
            continue
        airport = group[0].split('-')[0]
        verified[airport] += n
        heavy_share = quanta(heavy/n, .025)
        prop_share = quanta(prop/n, .025)
        # Encode the two independent class shares in one exact float via
        # integer percent fields. Both threshold records use the same key.
        mix = 1000*round(100*heavy_share)+round(100*prop_share)
        stream = first + len(result)
        for direction, name in enumerate(selected):
            x, y, z, h = ends[name]
            u, v = math.sin(h), math.cos(h)
            # Final sector from 19.25 km down to 0.9 km from the runway.
            # Fixed airport geometry uses public runway thresholds, so it
            # carries no measured track shape, dates or callsigns.
            distance = 10075
            half = 9175
            result.append(Corridor(round(x-distance*u), round(y-distance*v),
                                   round(z+distance*.0524), h,
                                   max(57., min(94., quanta(metres_per_second/n, 2))),
                                   -.0524, half, 26., mix, rates, stream, JET, APPROACH,
                                   direction if len(selected) == 2 else 2))
    return result, verified


def regional_bounds(x, y):
    # Dashboard partitions are deliberately broad and overlap no borders.
    # These are map envelopes, including the surrounding offshore corridor.
    if y >= 520000:
        return 'Scotland and northern waters'
    if x < -165000 and y < 280000:
        return 'Wales and Irish Sea'
    if y >= 250000:
        return 'northern England and southern Scotland'
    if x < -77000:
        return 'western England and Bristol Channel'
    return 'Midlands, eastern and southern England'


def bake(args):
    paths = sorted(args.scratch / f'{day}.json.gz' for day in args.day)
    if len(set(paths)) < 3 or len(set(paths)) != len(paths):
        raise ValueError('Select at least three distinct, verified historical dates')
    totals, flows, arrivals = Counter(), defaultdict(dict), defaultdict(lambda: defaultdict(list))
    source_days = {}
    for path in paths:
        with gzip.open(path, 'rt') as file:
            sample = json.load(file)
        day = sample['day']
        if path.name != f'{day}.json.gz' or day in source_days:
            raise ValueError('Historical archive dates disagree')
        source_days[day] = sample['parts']
        totals.update(sample['totals'])
        for key, row in sample['flows']:
            flows[tuple(key)][day] = row
        for (end, role), row in sample['arrivals']:
            n, speed, *bands = row
            arrivals[end][day].append([n, speed, n if role == HEAVY else 0,
                                       n if role == TURBOPROP else 0, *bands])
    ends, _ = runway_ends(args.scratch)
    through = through_routes(flows, len(paths), ends)
    finals, verified = approaches(arrivals, ends, len(paths), len(through)+1)
    result = through + finals
    if len(result) < 200 or len(verified) < 5:
        raise ValueError('Traffic bake did not cover the intended country and arrivals')
    through_roles = Counter(ROLE_NAMES[f.role] for f in through)
    centres = {(math.floor(f.x/GRID), math.floor(f.y/GRID)) for f in through}
    region_classes = defaultdict(Counter)
    for f in through:
        region_classes[regional_bounds(f.x, f.y)][ROLE_NAMES[f.role]] += 1
    if any(not through_roles[role] for role in ROLE_NAMES) or len(region_classes) != 5:
        raise ValueError('Coverage, models or minimum group counts did not survive filtering')
    altitude_histogram = Counter(next(k for k in ALT_EDGES[1:] if f.altitude < k) for f in through)
    binary = MAGIC+struct.pack('<II', len(result), ENTRY.size)+b''.join(f.pack() for f in result)
    approach_streams = {f.stream: f for f in finals}
    threshold_inputs = {}
    for name in ('airports.csv', 'runways.csv'):
        with (args.scratch/name).open('rb') as f:
            threshold_inputs[name] = hashlib.file_digest(f, 'sha256').hexdigest()
    summary = dict(sourceDays=source_days, ourAirportsSha256=threshold_inputs, totals=totals, cellSizeMetres=GRID,
                   cells=len(centres), roles=through_roles, countryEnvelope=region_classes,
                   altitudeCountsByUpperMetre=altitude_histogram, approachFlows=len(finals),
                   arrivalGates=verified, flowRecords=len(result), shippedBytes=len(binary),
                   sha256=hashlib.sha256(binary).hexdigest(),
                   hourlyRateByUtcBand=[round(sum(f.rates[k] for f in through)+
                                             sum(f.rates[k] for f in approach_streams.values()), 1) for k in range(8)],
                   meanAirborneByUtcBand=[round(sum(f.rates[k]*2*f.half_length/(3600*f.speed)
                                                  for f in through+list(approach_streams.values())), 1)
                                         for k in range(8)])
    report = json.dumps(summary, indent=2, sort_keys=True)
    (args.scratch/'coverage.json').write_text(report+'\n')
    # Midday airborne occupancy from the sample, prior to runtime density
    # or route scales. Use privacy-filtered aggregate cells and share no
    # direction, type, flight metadata, or exact observations in the map.
    observed = defaultdict(int)
    for (i, j, _, _, _), rows in generic(flows):
        observed[i, j] += sum(r[11]+r[12] for r in rows)
    map_cells = [[502+i*48, 108+j*48, round(samples*SAMPLE*100/(len(paths)*2*BAND))]
                 for (i, j), samples in sorted(observed.items()) if samples >= 20]
    (args.scratch/'map.json').write_text(json.dumps(dict(step=48, cells=map_cells), separators=(',', ':'))+'\n')
    tmp = args.output.with_suffix('.partial.bin')
    tmp.write_bytes(binary)
    tmp.replace(args.output)
    print(report)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('scratch', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('day', type=date.fromisoformat, nargs='+')
    bake(p.parse_args())


if __name__ == '__main__':
    main()
