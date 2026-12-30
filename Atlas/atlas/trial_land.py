"""Independent preview land and fabric selection. Never bake partial inputs
into the national pack. Existing surveyed tiles remain read-only.
"""
from terrain import *
import subprocess
def run(cmd,*args,env=None):
    print('preview',cmd,len(args),'options',flush=True)
    subprocess.run([sys.executable,'-u',*cmd.split(),*args],check=True,cwd=HOME,env=env)
def main():
    p=argparse.ArgumentParser()
    p.add_argument('ids',nargs='+');p.add_argument('--raw',action='store_true')
    p.add_argument('--fine',action='store_true');p.add_argument('--fabric',action='store_true')
    p.add_argument('--jobs',default='3')
    a=p.parse_args();stage=SRC.parent/'stage'
    allkeys=[tuple(map(int,v.split('_')))for v in a.ids]
    assert all(p in full for p in allkeys)
    keys=[name(*p)for p in allkeys]
    if a.raw:
        trial={**os.environ,'ATLAS_PACK':str(stage/'trial')}
        tests=[name(*p)for p in allkeys if p in areas and path(*p).is_file() and not (OUT/(name(*p)+'.pages')).is_file()]
        if tests:
            run('atlas/terrain.py',str(SRC.parent/'england.csv'),'--jobs',a.jobs,'--partial','--only',*tests,env=trial)
            run('atlas/photos.py','--trial',str(stage/'satellite'),'--jobs',a.jobs,'--only',*tests)
            run('atlas/bake.py','--trial',str(stage),'--jobs',a.jobs,'--only',*tests)
    if a.fine:
        run('atlas/native.py','--dst',str(stage/'Ridges'),'--scope','trial','--welsh','--scots','--jobs',a.jobs,'--only',*keys)
    if a.fabric:
        run('-m atlas.houses.pack','--trial',*keys)
        run('-m atlas.country.pack','--trial','--jobs',a.jobs,'--only',*keys)
    run('atlas/trial.py')
if __name__=='__main__':main()
