"""Rebuild only the newly stable 12 km survey districts in a private tree."""
from .revision import *
import subprocess
def roll(tag,jobs):
    assert NEW.is_dir() and (NEW/'ceh').samefile(EXT/'ceh')
    base=NEW/'metrics/revision'
    source=base/(tag+'.ready')
    assert source.is_file() and not (base/(tag+'.used')).exists()
    before=source.read_bytes()
    blocks=sorted(json.loads(before))
    if not blocks:return
    assert set(blocks)<={name(*q)for q in full}
    env=os.environ.copy()
    env.update(XC_CACHE=str(NEW),XC_PREVIOUS_SURVEYS=str(BACK),
               ATLAS_PACK=str(UPDATE/'pack/Atlas'),ATLAS_LIBFIELD=str(ROOT/'tmp/libfield.dylib'))
    for sub in ('pack/Ridges','pack/Houses','cache/native/pack','cache/roofs/stats/pack','cache/roofs/annotations/pack'):
        q=UPDATE/sub
        assert not q.is_symlink() and q.resolve().is_relative_to(UPDATE.resolve())
    def run(module,args):
        stamp('starting',module,len(blocks),'blocks')
        subprocess.run([sys.executable,'-um','atlas.'+module,'--jobs',str(jobs),*args,'--only',*blocks],
                       cwd=HOME,env=env,check=True)
    run('native',['--force','--scope','all','--scots','--welsh','--dst',str(UPDATE/'pack/Ridges')])
    run('houses.batch',['--force'])
    run('houses.decorate',[])
    changed=[]
    for k in blocks:
        for ext in ('.tint','.roof'):
            f=UPDATE/'pack/Houses'/(k+ext)
            assert f.is_file() and not f.is_symlink(),f
            if (ROOT/'pack/Houses'/f.name).read_bytes()!=f.read_bytes():changed.append(k)
    assert source.read_bytes()==before
    write(base/(tag+'.roofs'),('\n'.join(sorted(set(changed)))+'\n').encode())
    write(base/(tag+'.used'),before)
    stamp('revision',tag,len(blocks),'complete',len(set(changed)),'changed housing layouts')
if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('tag');p.add_argument('--jobs',type=int,default=3)
    a=p.parse_args();roll(a.tag,a.jobs)

