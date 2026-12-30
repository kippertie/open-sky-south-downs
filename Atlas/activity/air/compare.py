#!/usr/bin/env python3
"""Independent OpenSky arrival-rate check; emits airport aggregates only."""
import argparse
from collections import Counter
import csv
import gzip
from pathlib import Path

AIRPORTS = ('EGLL', 'EGKK', 'EGSS', 'EGCC', 'EGPH', 'EGPF', 'EGBB', 'EGGD', 'EGNT',
            'EGAA', 'EGPD', 'EGHQ', 'EGNM', 'EGGW', 'EGGP', 'EGNX')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('opensky', type=Path)
    args = p.parse_args()
    result = {code: Counter() for code in AIRPORTS}
    with gzip.open(args.opensky, 'rt', newline='') as f:
        reader = csv.reader(f)
        columns = next(reader)
        key, when = [columns.index(name) for name in ('destination', 'lastseen')]
        for row in reader:
            airport = row[key]
            if airport in result and row[when].startswith('2019-06-'):
                result[airport][int(row[when][11:13])//3] += 1
    for code in AIRPORTS:
        rows = result[code]
        print(code, round(sum(rows.values())/30, 1),
              *(round(rows[band]/90, 1) for band in range(8)))


if __name__ == '__main__':
    main()
