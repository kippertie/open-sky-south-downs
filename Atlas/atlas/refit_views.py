"""Regenerate just the views affected by new surveys or finer resolution.

Use the revision environment. A district may run while distant surveys
download, provided both its inputs and its neighbours have settled. The
final pass must see an empty pending set. A receipt binds the 12 km
footprint to the two terrain inputs plus all model and colour siblings.
"""
import argparse,collections,hashlib,json,time,os,traceback,shutil
from concurrent.futures import ProcessPoolExecutor,as_completed
from .terrain import SRC,name,panes,write,stamp,full,BACK
from .surface.batch import recipe,housing,work
from .surface.profiles import fingerprint
from .surface.scope import score,weights
from .surface.format import PACK,entry,index
from .surface.sources import imfile
from pathlib import Path

SRC_LOG=SRC/'surface/pack'
WHERE=PACK/'Surface'
REPORT=SRC/'metrics/revision'
BASIC=SRC.parents[1]

def verify_root():
    assert SRC.is_absolute() and SRC.parent.name=='update' and (SRC/'ceh').samefile(BASIC/'extension/ceh')
    assert WHERE.resolve()==WHERE and SRC_LOG.resolve()==SRC_LOG
    assert BACK==BASIC.parent
    assert (WHERE/'Index.bin').is_file() and (SRC_LOG).is_dir()
    assert len(list(WHERE.glob('*.pan')))==len(full)
    assert len(list((PACK/'Houses').glob('*.roof')))==len(full)
    assert (SRC/'priority/interest.npz').is_file()
    assert Path(os.environ['ATLAS_LIBFIELD']).samefile(BASIC/'tmp/libfield.dylib')

def snapshot(tag):
    assert tag.isalnum() or tag.replace('-','').isalnum()
    survey=json.loads((REPORT/(tag+'.json')).read_text())
    pending=set((REPORT/(tag+'.pending')).read_text().split())
    keys={name(*xy) for xy in full}
    assert set(survey)<=keys and pending<=keys
    stable=[xy for xy in full if all(name(*q) not in pending for q in panes(*xy))]
    assert not set(survey).difference(pending).difference(set().union(*(
           set(json.loads(p.read_text()))for p in REPORT.glob('*.used'))))
    return survey,pending,stable

def render_one(task):
    args,survey=task
    record=work(args)
    record['survey']=survey
    file=SRC_LOG/(name(record['x'],record['y'])+'.json')
    write(file,json.dumps(record).encode())
    return record

def statistics(where):
    return sum(f.stat().st_size for f in where.glob('*.pan'))

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('tag')
    parser.add_argument('--jobs',type=int,default=6)
    parser.add_argument('--plan',action='store_true')
    parser.add_argument('--final',action='store_true')
    parser.add_argument('--require-current',action='store_true')
    parser.add_argument('--limit',type=int)
    parser.add_argument('--maximum',type=float,default=130.)
    a=parser.parse_args()
    verify_root()
    assert 1<=a.jobs<=12 and 0<a.maximum<=130
    survey,pending,stable=snapshot(a.tag)
    if a.final:assert not pending and len(stable)==len(full) and not a.limit
    assert not a.require_current or a.final
    rank=score()
    def priority(q):
        w=weights(*q,rank)
        return (-float(w.max()),-float(w.mean()),q)
    sig=hashlib.sha256((recipe()+fingerprint(PACK)).encode()).hexdigest()[:16]
    stamp('recipe',sig,'settled',len(stable),'of',len(full))
    steps=[1]*16
    changes=collections.Counter()
    todo=[];seen={}
    for x,y in sorted(stable,key=priority):
        k=name(x,y)
        f=WHERE/(k+'.pan');meta=SRC_LOG/(k+'.json')
        rec=json.loads(meta.read_bytes())
        target=housing(PACK,x,y,sig,seen)
        cause=[]
        assert rec['x']==x and rec['y']==y and imfile(x,y).is_file()
        if not f.is_file() or f.stat().st_size!=96+rec['bytes']:cause.append('size')
        if rec.get('survey')!=survey.get(k):cause.append('survey')
        if rec['quality']!=92 or rec['steps']!=steps:cause.append('resolution')
        if rec['key']!=target:cause.append('geometry')
        if not cause:continue
        changes.update(cause)
        todo.append(((PACK,x,y,steps,target,False,92),survey.get(k)))
    prior=len(stable)-len(todo)
    stamp('repaint',len(todo),'current',prior,'pending neighbours',len(full)-len(stable),dict(changes))
    size=statistics(WHERE)
    if a.plan:return
    if a.require_current and todo:raise AssertionError('stale views after final pass')
    if a.limit:todo=todo[:a.limit]
    began=time.monotonic();done=0
    def progress():
        elapsed=round(time.monotonic()-began)
        record=dict(tag=a.tag,refreshed=done,current=prior+done,total=len(full),queued=len(todo)-done,
                    pending=len(full)-len(stable),size=size,seconds=elapsed,recipe=sig)
        write(REPORT/'views-progress.json',json.dumps(record).encode())
        stamp('settled views',prior+done,'/',len(full),'queue',len(todo)-done,round(size*1.e-9,3),'GB',elapsed,'seconds')
    progress()
    if size>a.maximum*1.e9:raise RuntimeError('review size before continuing')
    for start in range(0,len(todo),a.jobs*16):
        assert shutil.disk_usage(PACK).free>90e9
        with ProcessPoolExecutor(a.jobs)as pool:
            submitted=[pool.submit(render_one,u)for u in todo[start:start+a.jobs*16]]
            for future in as_completed(submitted):
                info=future.result()
                done+=1
                file=WHERE/(name(info['x'],info['y'])+'.pan')
                assert not file.is_symlink() and file.stat().st_size==info['bytes']+96
                if done%12==0 or done==len(todo):
                    size=statistics(WHERE);progress()
                    if size>a.maximum*1.e9:
                        for f in submitted:f.cancel()
                        raise RuntimeError('review size limit before proceeding')
    assert snapshot(a.tag)[:2]==(survey,pending)
    if a.final:
        assert done+prior==len(full)
        if not a.require_current:stamp(index(WHERE,True))
        else:
            for q in full:
                rec=json.loads((SRC_LOG/(name(*q)+'.json')).read_bytes())
                x,y,mask=entry(WHERE/(name(*q)+'.pan'))
                assert rec['panels']==(mask>>4).bit_count()==16-rec['sea'] and (x,y)==q
            stamp('current survey, model and resolution receipts checked in',len(full),'districts')
if __name__=='__main__':main()
