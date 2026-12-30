"""Simple mmap payload format for the close-range data. Each caller supplies a
dictionary of page ID to bytes. Files are standalone and little-endian."""
import struct
from pathlib import Path
def write(path,pages):
    path=Path(path)
    assert all(0<=i<382800 for i in pages)
    keys=sorted(i for i,v in pages.items() if len(v))
    tmp=path.with_suffix('.part')
    with tmp.open('wb') as out:
        out.write(struct.pack('<8sII',b'OSXCLD01',382800,len(keys)))
        for i in keys:
            n=len(pages[i])
            assert 0<n<=4194304
            out.write(struct.pack('<II',i,n))
        for i in keys:out.write(pages[i])
    assert tmp.stat().st_size<=2**31
    tmp.replace(path);print(path.name,len(keys),'pages',path.stat().st_size,'bytes')
