"""Lossless shipping pass, separate from the immutable geometric master."""
from ..terrain import SRC,HOME,write,name,stamp
from concurrent.futures import ThreadPoolExecutor,as_completed
from pathlib import Path
import hashlib,json,struct,subprocess,os,time,argparse
master=SRC.parent/'pack/Ridges'
delivery=SRC.parent/'compact'
def digest(file):
    with file.open('rb')as f:return hashlib.file_digest(f,'sha256').hexdigest()
def checksum(p):return p.stat().st_size,digest(p)
def run(source,dst,exe,jobs,prepare=False):
    mapping=(source/'Index.bin').read_bytes()
    magic,count,pages=struct.unpack_from('<8sII',mapping)
    assert magic==b'OSHILL01'and len(mapping)==16+8*count and 1<=count<=1968
    coords=list(struct.iter_unpack('<ii',mapping[16:]))
    assert len(set(coords))==len(coords)
    if prepare:
        # A first pass over revised blocks while other districts are
        # built. It may only publish files with matching input receipts.
        # The separate final run checks the complete national directory.
        assert source.parent.parent.name=='update'
        coords=[k for k in coords if not (source/(name(*k)+'.fine')).is_symlink()]
        count=len(coords)
        stamp('preparing',count,'revised blocks')
    root=dst/'Ridges';root.mkdir(parents=True,exist_ok=True)
    track=dst/'native-validation';track.mkdir(exist_ok=True)
    recipe=digest(HOME/'sky/src/AtlasReliefCodec.hpp')+digest(HOME/'atlas/codec/relief.cpp')
    def process(k):
        x,y=k;filename=name(x,y)+'.fine';inp=source/filename;out=root/filename
        assert inp.resolve()!=out.resolve()and not out.is_symlink()
        check=track/(name(x,y)+'.json')
        size,ref=checksum(inp)
        if out.is_file()and check.is_file():
            meta=json.loads(check.read_bytes())
            if meta['source']==ref and meta['codec']==recipe and checksum(out)==(meta['size'],meta['packed']):
                return meta,False
        tmp=out.with_name(filename+'.'+str(os.getpid())+'.partial')
        result=subprocess.run([exe,'pack',inp,tmp],check=True,stdout=subprocess.PIPE,text=True)
        n,converted,old,zipped,t0,t1,t2=result.stdout.split()
        assert int(old)+1616==size and int(zipped)+1616==tmp.stat().st_size
        assert 0<int(n)<=400 and 0<=int(converted)<=int(n) and int(zipped)<=int(old)
        assert checksum(inp)==(size,ref)
        info=dict(file=filename,source=ref,codec=recipe,packed=digest(tmp),
            original=size,size=tmp.stat().st_size,pages=int(n),converted=int(converted),
            read_us=float(t0),pack_us=float(t1),new_us=float(t2))
        tmp.replace(out);write(check,json.dumps(info).encode())
        return info,True
    before=after=total=smaller=built=0;read=decode=0.
    begin=time.monotonic()
    with ThreadPoolExecutor(jobs)as pool:
        tasks=[pool.submit(process,k)for k in coords]
        for j,t in enumerate(as_completed(tasks),1):
            info,did=t.result()
            built+=did
            before+=info['original'];after+=info['size']
            total+=info['pages'];smaller+=info['converted']
            read+=info['pages']*info['read_us']
            decode+=info['pages']*info['new_us']
            if j%30==0 or j==count or j==2:
                stamp('resident',j,'/',count,total,'pages',round(before/1e9,3),'to',round(after/1e9,3),'GB',
                    round(time.monotonic()-begin),'sec')
    if prepare:
        stamp('prepared',built,'of',count,'saving',round((before-after)*1.e-9,4),'GB for this set')
        return
    assert total==pages and (source/'Index.bin').read_bytes()==mapping
    assert {f.name for f in root.glob('*.fine')}=={name(x,y)+'.fine'for x,y in coords}
    write(root/'Index.bin',mapping)
    report=dict(blocks=count,pages=total,converted=smaller,original=before+len(mapping),packed=after+len(mapping),
                verified_bytes=total*(601*601*2+600*600),before_us=read/total,after_us=decode/total,
                codec=recipe,index=digest(source/'Index.bin'))
    write(dst/'relief.json',json.dumps(report,indent=2).encode())
    stamp('rebuilt',built,'saving',round((before-after)*1.e-9,4),'GB',round(read/total),round(decode/total),'us')
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--source',type=Path,default=master)
    p.add_argument('--out',type=Path,default=delivery)
    p.add_argument('--exe',type=Path,default=SRC.parent/'tmp/relief.base')
    p.add_argument('--jobs',type=int,default=3)
    p.add_argument('--prepare',action='store_true')
    a=p.parse_args();run(a.source,a.out,a.exe,a.jobs,a.prepare)
