#!/usr/bin/env python3
"""Stream an adsb.lol published UTC day into anonymous, coarse GB flow totals."""

import argparse
from collections import Counter
import csv
from datetime import date, datetime, time, timezone
import gzip
import hashlib
import io
import json
import math
from pathlib import Path
import re
import subprocess
import tarfile

import pyproj

# Inverse of the simulator's continuous offshore datum transform (EPSG 1314).
SIM = pyproj.Transformer.from_pipeline(
    'proj=pipeline step inv proj=tmerc lat_0=49 lon_0=-2 k=0.9996012717 '
    'x_0=400000 y_0=-100000 ellps=airy step proj=push v_3 step proj=cart '
    'ellps=airy step proj=helmert x=446.448 y=-125.157 z=542.06 rx=0.15 '
    'ry=0.247 rz=0.842 s=-20.489 convention=position_vector step inv '
    'proj=cart ellps=WGS84 step proj=pop v_3 step proj=unitconvert '
    'xy_in=rad xy_out=deg'
)
GRID = 48000
WEST, SOUTH, EAST, NORTH = -438000, -112200, 210000, 907800
SAMPLE = 45  # occupancy samples spaced in seconds; time bins are three UTC hours
BAND = 10800
BEARINGS = 12
ALT_EDGES = (0, 900, 1700, 3000, 5400, 7900, 9700, 11100, 12900, 16000)
LIGHT_HIGH, LIGHT_LOW, TURBOPROP, JET, HEAVY = range(5)

HIGH_TYPES = set('C150 C152 C162 C170 C172 C175 C177 C180 C182 C185 C206 C207 C208 C210 '
                 'C82R P68 P6T DHC2 DHC3 DHC6 DHC7 G72 J3 J5 PA11 PA12 PA14 PA18 PA20 '
                 'PA22 CH7A STOL SIRA MCR1 EURO A22 A24 G1 PNR3 RANS TL20 T200 ULTZ '
                 'SAVS TWEN GX R90F R212 C42 C42A C42B C42C'.split())
LOW_TYPES = set('C140 C303 C310 C320 C335 C340 C401 C402 C404 C410 C411 C414 C421 '
                'PA24 PA25 PA28 P28A P28B P28R P28T PA30 PA31 PA32 P32R P32T PA34 '
                'PA38 PA44 PA46 M600 P46T TBM7 TBM8 TBM9 PC12 PC21 DA20 DA40 DA42 DA50 DA62 '
                'SR20 SR22 S20R S22T DR20 DR22 DR25 DR30 DR40 D140 D250 D253 D31 D6 D7 '
                'M20P M20T BE23 BE24 BE33 BE35 BE36 BE55 BE56 BE58 B36T '
                'RV3 RV4 RV6 RV7 RV8 RV9 RV10 RV12 RV14 G115 G120 SLG2 SLG4 '
                'SRVL EUPA PIVI PITA C240 COL4 CB1 CH60 AA5 AA1 BD4 VELO RV1 VANS '
                'EXTR EA30 EA20 CAP2 CAP4 SF25 RF4 RF5 VENT T67 B105 B121'.split())
PROP_TYPES = set('AT43 AT44 AT45 AT46 AT72 AT73 AT75 AT76 DH8A DH8B DH8C DH8D '
                 'SF34 SB20 JS31 JS32 JS41 F27 F50 L410 SW3 SW4 B190 BE99 E110 E120 '
                 'BE10 BE20 BE30 BE40 B350 B390 B400 P180 D228 D328 CN35 C295'.split())
HEAVY_TYPES = set('A306 A30B A310 A332 A333 A337 A338 A339 A342 A343 A345 A346 A359 A35K '
                  'A388 B741 B742 B743 B744 B748 B74R B74S B762 B763 B764 B772 B773 '
                  'B77L B77W B778 B779 B788 B789 B78X DC10 MD11 MD10 IL96'.split())
# Test the existence of a point in the regional longitude strip before JSON decoding.
REGIONAL_POINT = re.compile(
    rb'\[\s*[0-9]+(?:\.[0-9]+)?,\s*(?:4[789]|5[0-9]|6[01])\.[0-9]+,\s*-?(?:[0-9]|1[0-2])\.[0-9]+,')


def metres(lon, lat):
    east, north = SIM.transform(lon, lat, direction='INVERSE')
    return east - 502000, north - 108000


def runway_ends(scratch):
    with (scratch / 'airports.csv').open() as f:
        airports = {r['ident']: r for r in csv.DictReader(f)
                    if r['iso_country'] in ('GB', 'IM', 'JE', 'GG') and r['iata_code']
                    and r['type'] in ('large_airport', 'medium_airport')}
    ends = {}
    with (scratch / 'runways.csv').open() as f:
        for r in csv.DictReader(f):
            airport = airports.get(r['airport_ident'])
            if not airport or r['closed'] == '1' or float(r['length_ft'] or 0) < 3500:
                continue
            if not all(r[k] for k in ('le_ident', 'he_ident', 'le_latitude_deg', 'he_latitude_deg',
                                      'le_longitude_deg', 'he_longitude_deg')):
                continue
            try:
                points = [metres(float(r[e+'_longitude_deg']), float(r[e+'_latitude_deg']))
                          for e in ('le', 'he')]
                for j, e in enumerate(('le', 'he')):
                    x, y = points[j]
                    if not (WEST <= x <= EAST and SOUTH <= y <= NORTH):
                        continue
                    far_x, far_y = points[1-j]
                    angle = math.atan2(far_x-x, far_y-y)
                    alt = float(r[e+'_elevation_ft'] or airport['elevation_ft'] or 0) * .3048
                    ends[r['airport_ident'] + '-' + r[e+'_ident']] = (x, y, alt, angle)
            except ValueError:
                continue
    index = {}
    for name, (x, y, _, angle) in sorted(ends.items()):
        for i in range(math.floor((x-25000)/GRID), math.floor((x+25000)/GRID)+1):
            for j in range(math.floor((y-25000)/GRID), math.floor((y+25000)/GRID)+1):
                index.setdefault((i, j), []).append((name, math.sin(angle), math.cos(angle)))
    return ends, index


def type_group(record):
    if record.get('dbFlags', 0) & 1:
        return None
    t = record.get('t', '')
    if t in HIGH_TYPES:
        return LIGHT_HIGH
    if t in LOW_TYPES:
        return LIGHT_LOW
    if t in PROP_TYPES:
        return TURBOPROP
    if t in HEAVY_TYPES:
        return HEAVY
    if re.fullmatch(r'A(31[89]|32[01N]|21N|22[013])|B(70[67]|71[27]|72[127]|73[0-9A-Z]|74[0]|75[23])'
                    r'|CRJ[0-9X]|E(13[145]|14[05]|17[059]|19[05E])|F(70|100)|RJ[178][05]'
                    r'|B462|B463|TTBJ|C[567][05678][0-9ABCJX]|GLF[2-7]|GLEX|GL[5678]T'
                    r'|F[25789]X|FA[12579][0X]|LJ[234567][0-9]|CL[356][05]|CL6[05]|PC24|E[357]5P', t):
        return JET
    # Exclude unclassified aircraft and rotor/glider categories; an observed
    # heavy classification is recorded on the transponder itself.
    for row in record['trace'][0:80]:
        if len(row) <= 8 or not isinstance(row[8], dict):
            continue
        category = row[8].get('category')
        if category in ('A4', 'A5'):
            return HEAVY
        if category == 'A3':
            return JET
        if category in ('A6', 'A7', 'B1', 'B2', 'B4', 'B6'):
            return None
    return None


def runway_match(index, ends, i, j, x, y, alt, bearing, rise):
    if alt > 1600 or rise > -1.2:
        return None
    dx, dy = math.sin(bearing), math.cos(bearing)
    best = None
    for name, u, v in index.get((i, j), ()):
        cross = dx*v-dy*u
        if abs(cross) > .26 or dx*u+dy*v < .9:
            continue
        tx, ty, tz, _ = ends[name]
        east, north = tx-x, ty-y
        along, across = east*u+north*v, abs(east*v-north*u)
        if not (2900 < along < 17500 and across < 360+along*.018):
            continue
        delta = abs(alt-tz-along*.0524)
        if delta > 125+along*.004:
            continue
        cost = across+delta*.6+abs(cross)*300.
        if best is None or cost < best[0]:
            best = (cost, name, along)
    return best


def observations(record, midnight, index, ends, flows, arrivals, totals):
    role = type_group(record)
    if role is None:
        return
    last_sample = -1
    last_terminal_sample = -1
    seen = set()
    gates = {}
    origin = record['timestamp'] - midnight
    for row in record['trace']:
        rel, lat, lon, feet, knots, heading, flags, climb = row[:8]
        if feet in (None, 'ground') or knots is None or heading is None or flags & 1:
            continue
        utc = origin + rel
        if not (0 <= utc < 86400 and 48.4 <= lat <= 61.1 and -10.5 <= lon <= 3.7):
            continue
        is_light = role in (LIGHT_HIGH, LIGHT_LOW)
        if not (36 <= knots <= (275 if is_light else 670) and 400 <= feet < 50000):
            continue
        if len(row) > 9 and row[9] not in ('adsb_icao', 'adsb_icao_nt', 'adsb_other', 'mlat', None):
            continue
        sample = int((utc+SAMPLE/2)//SAMPLE)
        terminal = int((utc+8)//16)
        if sample == last_sample and (is_light or terminal == last_terminal_sample):
            continue
        last_terminal_sample = terminal
        x, y = metres(lon, lat)
        if not (WEST <= x < EAST and SOUTH <= y < NORTH):
            continue
        alt, speed = feet * .3048, knots * .51444444
        rise = max(-24, min(24, (climb or 0) * .00508))
        # True north differs from OSGB grid north; convert via local convergence.
        h = math.radians(heading - (lon+2)*math.sin(math.radians(lat)))
        i, j = math.floor(x/GRID), math.floor(y/GRID)
        band = int(utc//BAND)
        matched = None if is_light else runway_match(index, ends, i, j, x, y, alt, h, rise)
        if matched:
            quality, runway, along = matched
            g = gates.get(runway)
            candidate = (quality + .035*abs(along-7000), band, speed, utc, role)
            if g is None or candidate[0] < g[0]:
                gates[runway] = candidate
        if sample == last_sample:
            continue
        last_sample = sample
        totals['samples'] += 1
        totals['roles'+str(role)] += 1
        if matched:
            continue
        level = next(k for k, edge in enumerate(ALT_EDGES[1:]) if alt < edge)
        heading_bin = round((h%(2*math.pi))*BEARINGS/(2*math.pi)) % BEARINGS
        key = (i, j, role, level, heading_bin)
        data = flows.setdefault(key, [0, 0, 0, 0, 0, 0, 0, 0] + [0]*8 + [0]*8)
        # Separate observation mass from distinct-aircraft support. Source
        # positions are accumulated to coarse cell moments in memory only.
        data[0] += 1
        data[1] += x
        data[2] += y
        data[3] += alt
        data[4] += speed
        data[5] += rise
        data[6] += math.sin(h)
        data[7] += math.cos(h)
        data[8+band] += 1
        seen.add((key, band))
    for key, band in seen:
        flows[key][16+band] += 1
    if seen or gates:
        totals['regionalFiles'] += 1
    for runway, (_, band, speed, _, _) in gates.items():
        data = arrivals.setdefault((runway, role), [0, 0] + [0]*8)
        data[0] += 1
        data[1] += speed
        data[2+band] += 1


class Archive(io.RawIOBase):
    """Verify each published part while reading the concatenated tar stream."""
    def __init__(self, parts):
        self.parts = iter(parts)
        self.current = None

    def readable(self):
        return True

    def close(self):
        if self.current is not None:
            self.current.kill()
            self.current.wait()
            self.current.stdout.close()
            self.current = None
        super().close()

    def readinto(self, target):
        while True:
            if self.current is None:
                part = next(self.parts, None)
                if part is None:
                    return 0
                url, self.size, self.digest = part
                self.count = 0
                self.hash = hashlib.sha256()
                self.current = subprocess.Popen(
                    ['curl', '-LfSs', '--retry', '0', '--connect-timeout', '20',
                     '--max-time', '900', url], stdout=subprocess.PIPE
                )
            count = self.current.stdout.readinto(target)
            if count:
                self.hash.update(target[:count])
                self.count += count
                return count
            result = self.current.wait()
            self.current.stdout.close()
            self.current = None
            if result or self.count != self.size or self.hash.hexdigest() != self.digest:
                raise ValueError('Archive part failed publisher byte-count or SHA-256 check')


def published(day):
    tag = f'v{day:%Y.%m.%d}-planes-readsb-prod-0'
    url = f'https://api.github.com/repos/adsblol/globe_history_{day.year}/releases/tags/{tag}'
    response = subprocess.check_output(['curl', '-LfSs', '--max-time', '45', url])
    assets = json.loads(response)['assets']
    parts = [(a['browser_download_url']+'?archive=full', a['size'], (a.get('digest') or '').removeprefix('sha256:'))
             for a in sorted(assets, key=lambda a: a['name'])
             if re.fullmatch(re.escape(tag)+r'\.tar\.[a-z]{2}', a['name'])]
    if len(parts) < 1 or not all(re.fullmatch(r'[0-9a-f]{64}', p[2]) for p in parts):
        raise ValueError('No release assets with publisher SHA-256 digests')
    return parts


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('day', type=date.fromisoformat)
    p.add_argument('scratch', type=Path)
    args = p.parse_args()
    day = args.day
    midnight = datetime.combine(day, time(), tzinfo=timezone.utc).timestamp()
    ends, index = runway_ends(args.scratch)
    assert ends, 'runway data unavailable'
    flows, arrivals, totals = {}, {}, Counter()
    parts = published(day)
    print(f'{day} streaming {len(parts)} parts, {sum(p[1] for p in parts)/1e9:.2f} GB', flush=True)
    with io.BufferedReader(Archive(parts), buffer_size=1024*1024) as stream:
        with tarfile.open(fileobj=stream, mode='r|', bufsize=1024*1024) as tar:
            for member in tar:
                if not member.isfile() or not re.search(r'/traces/.+\.json(?:\.gz)?$', '/'+member.name):
                    continue
                totals['files'] += 1
                if totals['files'] % 20000 == 0:
                    print(f'{day} {totals["files"]:,} files, {totals["samples"]:,} regional observations', flush=True)
                if member.size > 12_000_000:
                    raise ValueError('Unexpectedly large compressed trace')
                raw = tar.extractfile(member).read()
                raw = gzip.decompress(raw) if raw.startswith(b'\x1f\x8b') else raw
                if not REGIONAL_POINT.search(raw):
                    continue
                record = json.loads(raw)
                observations(record, midnight, index, ends, flows, arrivals, totals)
        # tar can see its end marker before the asset's padded tail.
        while stream.read(1024*1024):
            pass
    if totals['files'] < 10000 or totals['samples'] < 10000:
        raise ValueError('Historical sample failed coverage check')
    summary = dict(day=str(day), parts=parts, totals=totals,
                   flows=sorted(flows.items()), arrivals=sorted(arrivals.items()))
    output = args.scratch / f'{day}.json.gz'
    temp = output.with_suffix('.partial')
    with gzip.open(temp, 'wt', compresslevel=5) as f:
        json.dump(summary, f, separators=(',', ':'))
    temp.replace(output)
    print(day, dict(totals), len(flows), len(arrivals), flush=True)


if __name__ == '__main__':
    main()
