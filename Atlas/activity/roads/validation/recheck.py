"""Reproject the fixed cohort onto a new build. Retain the original
station selection, section, times, directions and official vehicle counts.
Change a gate only when a same-number ramp is decisively closer.
"""
from pathlib import Path
import json,sys,runpy

def audit(root,out,fixed=False):
    api=runpy.run_path(str(Path(__file__).with_name('select.py')))
    current=api['load_geometry'](root,out)
    src=root/'validation'
    before=json.loads((src/'sites.json').read_text())
    detailed={int(row.split()[0]) for row in (src/'gates.in').read_text().splitlines() if row.strip().endswith(' 1')}
    for site in before['sites']:
        data=current[site['site']]
        chosen=[next(p for p in data if p['index']==q['index'] and p['part']==q['part']) for q in site['gates']]
        valid=[p for p in data if p['owner']==p['part'] and p['osm'][0]==site['code'] and
                site['kind'] in ('M','A') and p['one'] and 16<=p['osmType']<=20 and
                p['straight']>.77 and p['leftEdge']>=14.]
        if valid and not fixed:
            a=min(valid,key=lambda p:p['distance'])
            b=min(p['distance'] for p in chosen)
            d=a['distance']
            if d<=14 and (b>=max(d+14,23) or (d<=3.5 and b>=max(11.,d+9.))):
                print('Direct branch',site['road'],site['site'],round(b,1),'->',round(d,1))
                chosen=[a]
                site['match']='Individual ramp'
        site['gates']=chosen
    for name in ['sites.json','gates.in']:
        assert not (out/name).is_symlink()
    (out/'sites.json').write_text(json.dumps(before,separators=(',',':'))+'\n')
    (out/'gates.in').write_text(''.join(f"{r['site']} {g['part']} {g['index']} {g['arc']:.7f} {int(r['site'] in detailed)}\n"
        for r in before['sites'] for g in r['gates']))

if __name__=='__main__':audit(Path(sys.argv[1]),Path(sys.argv[2]),'--fixed' in sys.argv)
