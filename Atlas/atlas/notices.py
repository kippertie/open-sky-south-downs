"""Check collection coverage and assemble the app's licence and help texts."""
import json,re,sys,os
from pathlib import Path
from .terrain import HOME
names={'national-lidar-programme':'Land LiDAR Programme','coastal/coastal-2025-2026':'Scottish Coastal LiDAR Survey 2026',
       **{'phase-'+str(n):'Phase '+str(n)for n in range(1,7)},
       'orkney-islands-council-23':'Orkney 2023','outer-hebrides/2019':'Outer Hebrides 2019','hes/luing':'Luing'}
def generate():
    sky=HOME/'sky';notes=sky/'Notices'
    rows=[]
    for line in (HOME/'atlas/scotland/README.md').read_text().splitlines():
        if not line.startswith('| '):continue
        cols=line.strip('|').split('|')
        if len(cols)!=3:continue
        part,form,credit=[s.strip() for s in cols]
        if part not in names.values():continue
        urls=re.findall(r'\[D[ST]M catalogue\]\((https://[^)]+)\)',credit)
        assert len(urls)==(2 if ' and ' in form else 1),line
        rows.append(f'{part} · {form}\n'+credit.split(' [')[0].strip()+'\n'+'\n'.join(urls))
    assert sum(x.count('https://')for x in rows)==2*len(names)
    assert {x.split(' · ')[0]for x in rows}==set(names.values())
    intro=(HOME/'atlas/AtlasCredits.txt').read_text().replace('{SCOTLAND}','\n\n'.join(rows))
    file='Data-licences.txt'
    s=(notes/file).read_text()
    legacy=s[s.index('South Downs   /   Pilot test 0.20'):]
    texts={file:intro.rstrip()+'\n\n'+legacy}
    for f in ('Lasham XC.txt','Airspace.txt'):texts[f]=(notes/f).read_text()
    for folder in (notes,sky/'Data'):
        for f,content in texts.items():
            if '--write' in sys.argv:(folder/f).write_text(content)
            assert (folder/f).read_text()==content,(folder,f)
    if '--check-inputs' in sys.argv:
        a=Path(os.environ['A'])
        manifest=json.loads((a/'update/cache/scotland/footprints.json').read_bytes())
        assert {x['dataset'] for x in manifest}==set(names)
        assert all(x['kind'] in ('dsm','dtm') and x['path'].lower().endswith('.tif') for x in manifest)
        print('Verified',len(manifest),'selected survey rasters')
    print('Notices agree for',len(names),'Scottish collections and',len(rows),'credit lines')
if __name__=='__main__':generate()
