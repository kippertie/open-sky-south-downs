"""Reuse verified compressed files by copy-on-write on the build volume.
The final compressor revalidates source, codec and output hashes itself.
"""
from pathlib import Path
from .terrain import SRC
from .england_extension import clone
def seed():
    root=SRC.parent
    assert root.name=='Atlas' and root.resolve()==root
    original=root/'compact';out=root/'update/compact'
    assert out.resolve()==out and original!=out and (original/'relief.json').is_file()
    for path,suffix in [('Ridges','.fine'),('native-validation','.json')]:
        dst=out/path;dst.mkdir(exist_ok=True,parents=True)
        count=0;retained=0
        for f in sorted((original/path).glob('*'+suffix)):
            if (dst/f.name).exists():
                assert not (dst/f.name).is_symlink()and not (dst/f.name).samefile(f)
                retained+=1
                continue
            assert not f.is_symlink() and f.is_file()
            clone(f,dst/f.name);count+=1
        print(path,count,'seeded',retained,'pre-existing')
if __name__=='__main__':seed()
