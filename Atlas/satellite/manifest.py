"""Write a compact survey manifest without any paths to personal files."""
from pathlib import Path
import argparse,json,csv
import numpy as np
import cv2
from PIL import Image
from fetch import href
from seasonal import Seasonal
from horizon import Domain,file
from composite import credit,REVISION
from verify import inspect,checked_digest

def alignment(root,pack,cells,dom,baked):
    """Check geography and orientation against the survey inside each JPEG."""
    stations=[]
    s=Seasonal(root)
    with Image.open(pack/'Horizon.jpg') as frame,Image.open(pack/'Water.png') as sea:
        for x,y in cells:
            # Avoid the 1 km feather margin and any change due to sea state.
            i=(x-dom.west)//40+30
            j=(dom.north-y-12000)//40+30
            box=(i,j,i+240,j+240)
            land=np.asarray(sea.crop(box))[:,:,0]==0
            if land.sum()<1000:continue
            observed=np.asarray(frame.crop(box))
            if baked:
                with Image.open(pack/f'{x}_{y}.jpg') as tile:
                    detail=np.asarray(tile.crop((124,124,1084,1084)))
            else:
                detail=s.read(x+1200,y+1200,9600,9600)[0][::-1]
            reference=cv2.resize(detail,(240,240),interpolation=cv2.INTER_AREA)
            error=float(np.abs(observed.astype('i2')-reference)[land].mean())
            if error>4.:raise ValueError(f'Unexpected displacement or colour drift at {x} {y}')
            stations.append(error)
    if not stations:raise ValueError('No common land samples')
    return {'blocks':len(stations),'mean_absolute_rgb_error':round(float(np.mean(stations)),4),
            'worst_block_mean_absolute_rgb_error':round(max(stations),4)}

def main(root,region,pack,qa,output,check_inputs=False):
    cells=json.loads(region.read_text())
    report=json.loads((qa/'report.json').read_text())
    if report['total']!=len(cells) or report['ready']!=len(cells) or report['nonidentical']:
        raise ValueError('Complete a fresh seam check before exporting')
    records=[json.loads(Seasonal(root).path(x,y).with_suffix('.json').read_text()) for x,y in cells]
    if any(r.get('revision')!=REVISION for r in records):raise ValueError('Mixed survey revisions')
    detail={n for r in records for n in r['source']}
    rescue={n for r in records for n,v in r.get('rescue',{}).items() if v}
    wide=json.loads((root/'Horizon.json').read_text())
    dom=Domain(pack/'Far.dtm')
    if list(dom.bounds)!=wide['bounds']:raise ValueError('Outer grid changed')
    if wide['survey']+wide['baked']!=len(cells):raise ValueError('Incomplete high-resolution coverage')
    frames,checks=inspect(pack)
    registration=alignment(root,pack,cells,dom,wide['baked'])
    allnames=sorted(detail|rescue|set(wide['scenes']))
    output.mkdir(exist_ok=True,parents=True)
    with (output/'sentinel-scenes.csv').open('w',newline='',encoding='utf8') as f:
        rows=csv.writer(f)
        rows.writerow(['Earth Search item','Acquired','MGRS tile','Processed for','True colour source','Colour input spacing m','Cached colour SHA256','Scene classification source','Cached classification SHA256'])
        for n in allnames:
            roles=[k for k,pool in [('local colour',detail),('residual repair',rescue),('horizon',wide['scenes'])] if n in pool]
            t=file(root,n,'TCI');s=file(root,n,'SCL')
            def digest(path):
                expected=json.loads(path.with_suffix('.json').read_text())['sha256']
                if check_inputs and checked_digest(path)!=expected:raise ValueError('Input checksum failed '+path.name)
                return expected
            rows.writerow([n,n[10:14]+'-'+n[14:16]+'-'+n[16:18],n[4:9],', '.join(roles),
                href(n,'TCI'),40 if t.parent.name=='overview' else 10,digest(t),
                href(n,'SCL'),digest(s)])
    def contribution(season,date):
        return round(sum(r[season].get(date,0.) for r in records)/len(records),8)
    result={
        'credit':credit(allnames)+' Contains OS data © Crown copyright and database right 2026.',
        'reference_system':'EPSG:27700',
        'sentinel_scenes':len(allnames),
        'acquisition_years':sorted(set(int(n[10:14]) for n in allnames)),
        'local_scenes':len(detail|rescue),
        'water_checks':checks,
        'local_to_horizon_registration':registration,
        'survey':{
            'blocks':len(records),'local_spacing_m':10,'side_m':12000,'padding_m':200,
            'identical_400m_overlaps':report['pairs'],'nominal_block_area_km2':len(records)*144,
            'mean_spring_confidence_including_perimeters':report['mean_spring_confidence'],
            'mean_off_season_summer_fill_including_perimeters':report['mean_other_season'],
            'mean_2024_07_29_summer_weight_including_perimeters':contribution('summer','0729'),
            'mean_2024_05_20_spring_weight_including_perimeters':contribution('spring','0520'),
            'mean_2025_07_12_summer_weight_including_perimeters':contribution('summer','0712'),
            'extra_observation_pixels_including_perimeters':sum(sum(r.get('rescue',{}).values()) for r in records),
            'interpolated_pixels_including_perimeters':sum(r.get('interpolated',0) for r in records),
            'sampled_pixels_including_perimeters':len(records)*1240*1240},
        'horizon':{k:v for k,v in wide.items() if k!='scenes'},'assets':frames}
    (output/'imagery-validation.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n')
    print(json.dumps(result,indent=2,ensure_ascii=False))
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for k in ('root','region','pack','qa','out'):p.add_argument(k,type=Path)
    p.add_argument('--check-inputs',action='store_true',help='Recalculate all colour and classification input hashes')
    args=p.parse_args();main(args.root,args.region,args.pack,args.qa,args.out,args.check_inputs)
