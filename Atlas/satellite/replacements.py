"""Check replacement blocks against their previous cached imagery."""
from pathlib import Path
import json,os,shutil,sys
import numpy as np
import rasterio as rio
from seasonal import blend,SIZE,HALO,Seasonal

def remember(path,record,updated):
    prior=json.loads(path.with_suffix('.json').read_text())
    if prior['sha256']==record['sha256']:return
    dest=path.parent.parent/'previous'
    dest.mkdir(exist_ok=True)
    old=dest/path.name
    if not old.exists():
        for src in (path.with_suffix('.json'),path):
            try:os.link(src,dest/src.name)
            except OSError:shutil.copy2(src,dest/src.name)
    with rio.open(old) as d:
        original=d.read().transpose(1,2,0)[::-1].copy()
    field=np.ones(original.shape[:2],'f4')
    def plates(rgb):
        return blend(rgb[:,:,:3],rgb[:,:,3:6],rgb[:,:,6].astype('f4')/255.,field)
    a,b=plates(original);c,d=plates(updated)
    side=HALO//10-4
    cut=np.s_[side:-side,side:-side]
    summer=np.abs(c[cut].astype('i2')-a[cut]).max(2)
    spring=np.abs(d[cut].astype('i2')-b[cut]).max(2)
    visible=np.maximum(summer,spring)
    summary={'e':record['e'],'n':record['n'],'first_confidence':round(float(original[cut][:,:,6].mean()/255.),6),
             'new_confidence':round(float(updated[cut][:,:,6].mean()/255.),6),
             'summer_pixels':int((summer>=4).sum()),'spring_pixels':int((spring>=4).sum()),
             'any_change_pixels':int((visible>0).sum()),'marked_change_pixels':int((visible>=4).sum()),
             'maximum_change':int(visible.max()),'mean_change':round(float(visible.mean()),6),
             'new_hash':record['sha256']}
    (dest/(path.stem+'.delta')).write_text(json.dumps(summary)+'\n')

def recheck(root,pack,out):
    records=[];affected=[];eligible=[]
    for path in sorted((root/'previous').glob('*.delta')):
        row=json.loads(path.read_text())
        meta=Seasonal(root).path(row['e'],row['n']).with_suffix('.json')
        if json.loads(meta.read_text())['sha256']!=row['new_hash']:continue
        dst=pack/f"{row['e']}_{row['n']}.jpg"
        row['stale']=dst.exists() and dst.stat().st_mtime_ns<meta.with_suffix('.tif').stat().st_mtime_ns
        if row['stale'] and row['any_change_pixels']:affected.append([row['e'],row['n']])
        if row['stale'] and row['marked_change_pixels']>=100:eligible.append([row['e'],row['n']])
        records.append(row)
    out.mkdir(parents=True,exist_ok=True)
    (out/'changes.json').write_text(json.dumps(records,indent=2)+'\n')
    (out/'rebake.json').write_text(json.dumps(affected)+'\n')
    (out/'material.json').write_text(json.dumps(eligible)+'\n')
    print('changed',len(records),'stale',len(affected),'material',len(eligible),'pixels',sum(r['marked_change_pixels'] for r in records))
if __name__=='__main__':
    recheck(*[Path(v) for v in sys.argv[1:4]])
