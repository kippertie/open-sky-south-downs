"""Make the standalone viewer and a separate static edition for the atlas.

Input directories contain only the simulator inspection renderer's WebP
outputs. Filenames in the manifest are stable for links, with a file hash in
the served image URL to invalidate the cache after a model is improved.
"""
from pathlib import Path
import argparse,base64,shutil,json,os,hashlib,re,io,csv
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
from notes import text
SOURCE=Path(__file__).resolve().parent

def digest(data):return hashlib.sha256(data).hexdigest()[:12]
def js(o):return json.dumps(o,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')
def webp(data):return 'data:image/webp;base64,'+base64.b64encode(data).decode('ascii')
def save(path,data):
    path.parent.mkdir(parents=True,exist_ok=True)
    if path.exists()and path.read_bytes()==data:return
    tmp=path.with_suffix('.writing')
    tmp.write_bytes(data);os.replace(tmp,path)

def comparison(work,batch):
    """One consistent camera and one set of triangle counts per subject."""
    location=work/(batch+'-distance')
    if not location.with_suffix('.csv').exists():return {}
    groups={}
    with location.with_suffix('.metrics.csv').open() as f:
        table={row['view']:int(row['triangles']) for row in csv.DictReader(f)}
    with location.with_suffix('.csv').open() as f:
        for row in csv.DictReader(f):
            key=row['view']
            assert row['book']==batch and key==row['code']+'-distance-'+row['tier']
            groups.setdefault(row['code'],[]).append((key,table[key]))
    steps={3:['Close','Middle','Far'],4:['Close','Near','Middle','Far'],
           5:['Close','Near','Middle','Far','Horizon']}
    for code,rows in groups.items():
        names=steps[len(rows)]
        assert [int(key[-1]) for key,n in rows]==list(range(len(rows)-1,-1,-1))
        groups[code]=[(key,f'{name} · {n:,} triangles') for name,(key,n) in zip(names,rows)]
    return groups

def earlier(work,batch):
    """Optional local comparison with a previous edition's first angle.
    Match the renderer's full camera, style, light and pose arguments.
    The names of the source batches never enter the web edition.
    """
    pair=work/(batch+'.previous')
    if not pair.exists():return {}
    name=pair.read_text().strip()
    if not re.fullmatch(r'[a-zA-Z0-9_-]+',name):raise ValueError(name)
    def settings(book):
        return {k:args for k,*args in (r.split() for r in (work/(book+'.txt')).read_text().splitlines() if r.strip())}
    current,old=settings(batch),settings(name)
    return {k:work/name/(k+'.webp') for k,v in current.items()
            if k.endswith('-1') and old.get(k)==v}

def pictures(work,batches):
    books={}
    past={}
    tiers={}
    for batch in batches:
        folder=work/batch
        tiers.update(comparison(work,batch))
        past.update(earlier(work,batch))
        for t in json.loads(folder.with_suffix('.json').read_bytes()):
            if t['code'] in books:raise ValueError('Repeated subject '+t['code'])
            for key,label in t['pictures']:
                if not re.fullmatch(r'[a-z0-9-]+',key):raise ValueError(key)
                if not (folder/(key+'.webp')).is_file():raise FileNotFoundError(key)
            books[t['code']]=(folder,text(t))
    needed={}
    order=['Birds','Pasture','Deer','Dogs','Trails','People','Roads','Two wheels','Heavy vehicles','Rail','Boats','Machinery','Aircraft']
    page=[]
    for name in order:
        for code,(folder,t) in books.items():
            if t['group']!=name:continue
            for key,label in t['pictures']:
                assert key not in needed
                needed[key]=folder/(key+'.webp')
            first=t['pictures'][0][0]
            if first in past:
                key=code+'-previous'
                assert key not in needed
                needed[key]=past[first]
                t['pictures'].append([key,'Earlier design'])
            for key,label in tiers.get(code,[]):
                assert key not in needed
                t['pictures'].append([key,label])
                needed[key]=work/(folder.name+'-distance')/(key+'.webp')
            page.append(t)
    if len(page)!=len(books):raise ValueError('Unsorted collection')
    def render(pair):
        key,path=pair
        b=path.read_bytes()
        with Image.open(io.BytesIO(b))as pic:
            assert pic.format=='WEBP' and pic.mode=='RGB'
            assert pic.width*2==pic.height*3 and 900<=pic.width<=1800
            assert not ({'comment','icc_profile','exif','xmp'}&pic.info.keys())
            small=pic.resize((438,292),Image.Resampling.LANCZOS)
            thumbnail=io.BytesIO()
            small.save(thumbnail,'WEBP',quality=83,method=4)
        return [(key,b),('mini-'+key,thumbnail.getvalue())]
    files={}
    with ThreadPoolExecutor(max_workers=6)as pool:
        for objects in pool.map(render,needed.items()):
            for key,data in objects:files[key]=data
    return page,files

def assemble(work,batches,output):
    page,files=pictures(work,batches)
    assert page and len(files)>=2*len(page)
    template=(SOURCE/'guide.html').read_text()
    script=(SOURCE/'guide.js').read_text().replace('%%CATALOGUE%%',js(page))
    def html(mapping,offline=False):
        src=script.replace('%%PLATES%%',js(mapping))
        result=template.replace('%%SCRIPT%%',src)
        if offline:
            result=re.sub(r'<a id="map" href="\./">.*?</a>','<span class="serial">Offline</span>',result)
        assert '%%' not in result and not re.search(r'/Volumes/|/U[s]ers/|localhost|https?://|file:|<iframe|<form|<script src|fetch\(|XMLHttpRequest|WebSocket|sendBeacon',result,re.I)
        return result.encode('utf8')
    folder=work/'site'; images=folder/'plates'
    images.mkdir(exist_ok=True,parents=True)
    names={key:key+'-'+digest(data)+'.webp' for key,data in files.items()}
    for key,data in files.items():save(images/names[key],data)
    save(folder/'gallery.html',html({k:'./plates/'+v for k,v in names.items()}))
    # Files from previous studies are kept outside the export directory.
    wanted=set(names.values())
    for old in images.glob('*.webp'):
        if old.name not in wanted:
            (work/'retired').mkdir(exist_ok=True)
            os.replace(old,work/'retired'/old.name)
    dest=output/'Open Sky Atlas - Model gallery.html'
    portable=html({key:webp(data)for key,data in files.items()},True)
    save(dest,portable)
    print(f'{len(page)} subjects, {len(files)//2} photographs, {sum(map(len,files.values()))/1e6:.2f} MB with thumbnails. Offline viewer {len(portable)/1e6:.2f} MB.')
    marker={'books':batches,'subjects':len(page),'views':len(files)//2,'document':digest((folder/'gallery.html').read_bytes())}
    marker['compared']=sum(sum(k.startswith(t['code']+'-distance-') for k,_ in t['pictures'])>1 for t in page)
    marker['earlier']=sum(any(k==t['code']+'-previous' for k,_ in t['pictures'])for t in page)
    print(f"{marker['compared']} distance comparisons, {marker['earlier']} earlier views.")
    save(work/'edition.json',js(marker).encode())
    return marker

if __name__=='__main__':
    cli=argparse.ArgumentParser()
    cli.add_argument('workspace',type=Path)
    cli.add_argument('outputs',type=Path)
    cli.add_argument('batch',nargs='+')
    args=cli.parse_args()
    assemble(args.workspace,args.batch,args.outputs)

