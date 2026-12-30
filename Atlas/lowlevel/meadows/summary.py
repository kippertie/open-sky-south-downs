"""Summarise the independent meadow geometry regression, using Python 3."""
import csv
import json
import math
import sys

with open(sys.argv[1], encoding='utf-8', newline='') as source:
    rows = [{key: float(v) if key in ('us', 'metres', 'drainLength') else int(v) for key, v in row.items()}
            for row in csv.DictReader(source)]
if not rows or len({row['id'] for row in rows}) != len(rows):
    raise ValueError('Empty input or repeated page IDs')


def describe(group):
    n = len(group)
    if not n:
        return None

    def stats(field):
        series = sorted(r[field] for r in group)
        return dict(mean=round(sum(series) / n, 2),
                    median=series[(n - 1) // 2],
                    p95=series[math.ceil(n * .95) - 1],
                    maximum=series[-1])

    def totals(names):
        return {name: sum(r[name] for r in group) for name in names.split()}

    geometry = totals('arable turf groups sprays heads clods triangles '
                      'banks bank_triangles damp paths slopes fringe umbels raised '
                      'drains rushes drain_triangles paddock meadow cereal stubble hay '
                      'sheltered blooms ears scatter low')
    supporting = sum(geometry[name] for name in ('arable', 'turf', 'bank_triangles', 'drain_triangles'))
    if sum(r['visible'] for r in group) != supporting:
        raise ValueError('Surface triangle totals differ from observed geometry')
    if geometry['banks'] < geometry['raised']:
        raise ValueError('More raised banks than verge runs')
    if geometry['banks'] != sum(geometry[k] for k in ('paddock', 'meadow', 'cereal', 'stubble', 'hay')):
        raise ValueError('Verge count disagrees with the five parcel classes')
    if sum(r['plant_faces'] for r in group) + supporting != geometry['triangles']:
        raise ValueError('Planted and ground face counts disagree')
    checked = totals('water road airfield building path other plant_hits')
    area = (geometry['arable'] + geometry['turf']) * 12.5 / 1e6
    return dict(pages=n, km2=round(.36*n, 2),
                pages_with_geometry=sum(r['triangles'] > 0 for r in group),
                geometry=geometry,
                verge_run_km=round(sum(r['metres'] for r in group)/1000, 2),
                drain_link_km=round(sum(r['drainLength'] for r in group)/1000, 2),
                pages_with_verges=sum(r['banks'] > 0 for r in group),
                pages_with_channel_links=sum(r['drains'] > 0 for r in group),
                surface_triangle_km2_before_feathering=round(area, 4),
                triangles_per_page=stats('triangles'),
                microseconds_per_page=stats('us'),
                surface_centres_checked=sum(r['visible'] for r in group),
                plant_centres_checked=sum(r['plant_faces'] for r in group),
                flagged_centres=checked)


out = {'all': describe(rows)}
for level in range(1, 4):
    out[f'tier_{level}'] = describe([r for r in rows if r['tier'] == level])
print(json.dumps(out, indent=2))
if any(out['all']['flagged_centres'].values()):
    raise SystemExit('Please investigate flagged overlap centres')
