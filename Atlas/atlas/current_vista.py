"""The visibility audit and soaring starts must use the same in-date chart as the app.
The cache and temporary files live outside the distribution tree.
"""
from pathlib import Path
import subprocess,time,datetime,hashlib,tempfile,json
from contextlib import contextmanager
HOME=Path(__file__).resolve().parents[1]

DAYS=28
def cycle(now):
    # Anchor specified by the native UK AIRAC reader.
    return 86400*((int(now)//86400-20811)//DAYS*DAYS+20811)

def digest(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

@contextmanager
def verified(archive):
    tool=HOME/'sky/build/tests/AtlasAIP'
    path=Path(archive).expanduser()
    if path.suffix.lower()!='.zip':raise ValueError('Supply the current full UK AIP ZIP, as downloaded in Atlas.')
    if not tool.is_file():raise FileNotFoundError('Run make -C sky aipcheck')
    if path.is_symlink() or not path.is_file() or not 50000<path.stat().st_size<25000000:
        raise ValueError('Invalid AIP input file')
    now=int(time.time())
    stamp=cycle(now)
    with tempfile.TemporaryDirectory(prefix='UK-cycle-')as td:
        text=Path(td)/'validated.tsv'
        sha=digest(path)
        subprocess.run([tool,path,text,str(now)],check=True)
        if sha!=digest(path) or cycle(time.time())!=stamp:raise RuntimeError('Input or cycle changed')
        yield text,dict(effective=stamp,expires=stamp+28*86400,edition=datetime.datetime.fromtimestamp(
                     stamp,datetime.timezone.utc).date().isoformat(),archive=sha,validated=digest(text))
        if cycle(time.time())!=stamp:raise RuntimeError('AIRAC change during scenery review')

def check(folder,now=None):
    folder=Path(folder)
    info=json.loads((folder/'cycle.json').read_bytes())
    stamp=cycle(time.time() if now is None else now)
    if info['effective']!=stamp or info['expires']!=stamp+28*86400:
        raise RuntimeError('Expired visibility review. Rerun with the current UK AIP edition.')
    for k in ('baseline','cautious'):
        if digest(folder/(k+'.npz'))!=info[k]:raise RuntimeError('Changed visibility inputs')
    return info

def load(folder):
    import numpy as np
    folder=Path(folder)
    check(folder)
    def values(filename):
        with np.load(folder/(filename+'.npz'))as f:
            out={key:f[key]for key in ('vista','high','low')}
        for k,v in out.items():
            shape=(2,1700,1080) if k=='vista' else (1700,1080)
            if v.shape!=shape or not np.isfinite(v).all():raise ValueError('Invalid priority grid')
        return out
    return values('baseline'),values('cautious')

