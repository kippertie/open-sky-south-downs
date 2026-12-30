"""Standalone macOS ZIP64 writer and readback. No links or metadata forks."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib,os,shutil,stat,time,zipfile
from airspace.audit import check
from sky.Tools.Bundle import stamp

CHUNK=4<<20
# The largest scenery streams already contain compressed images or deltas.
STORED={'.pan','.pages','.fine','.beds','.roof','.fell','.tide','.jpg','.png','.icns','.jpeg','.gz'}

def files(root):
    if not root.is_dir() or root.is_symlink():raise ValueError(root)
    names=set()
    for p in sorted(root.rglob('*')):
        key=p.relative_to(root.parent).as_posix()
        if p.is_symlink() or not (p.is_file() or p.is_dir()):raise ValueError(key)
        folded=key.casefold()
        if folded in names:raise ValueError(key)
        names.add(folded)
        if p.is_file():
            if p.name.startswith('.') or '\\' in key or '\n' in key:raise ValueError(key)
            yield key,p

def digest(src,dest=None):
    sha=hashlib.sha256()
    while blk:=src.read(CHUNK):
        sha.update(blk)
        if dest is not None:dest.write(blk)
    return sha.hexdigest()

def write_zip(root,target):
    listing={}
    mark=n=0
    with zipfile.ZipFile(target,'x',allowZip64=True,strict_timestamps=False,compresslevel=2) as z:
        for key,p in files(root):
            info=zipfile.ZipInfo.from_file(p,key,strict_timestamps=False)
            info.create_system=3
            mode=stat.S_IFREG|(0o755 if p.stat().st_mode&0o111 else 0o644)
            info.external_attr=mode<<16
            if p.suffix.lower() not in STORED:
                info.compress_type=zipfile.ZIP_DEFLATED
                info._compresslevel=2
            with p.open('rb') as src,z.open(info,'w',force_zip64=info.file_size>=zipfile.ZIP64_LIMIT) as dest:
                listing[key]=[info.file_size,mode,digest(src,dest)]
            n+=info.file_size
            if n-mark>=5e9:
                mark=n;stamp('Archived',len(listing),'files,',round(n/1e9,2),'GB from app')
    if not listing:raise ValueError('No files')
    return listing

def readback(path,listing):
    check(path)
    mark=n=0
    with zipfile.ZipFile(path) as z:
        if z.namelist()!=list(listing):raise ValueError('File order or names changed')
        for info in z.infolist():
            size,mode,sha=listing[info.filename]
            if (size!=info.file_size or info.external_attr>>16!=mode or
                not stat.S_ISREG(mode) or info.flag_bits & 1):raise ValueError(info.filename)
            with z.open(info) as f:
                if digest(f)!=sha:raise ValueError('Archive mismatch '+info.filename)
            n+=size
            if n-mark>=5e9:
                mark=n;stamp('Recovered',round(n/1e9,2),'GB including ZIP CRC and per-file SHA-256')
    stamp('Matched',len(listing),'files and permissions,',n,'bytes')
    return n

def pack(root,output,*,reserve=0,limit=None):
    if output.exists() or output.is_symlink():raise FileExistsError(output)
    output.parent.mkdir(parents=True,exist_ok=True)
    check(root)
    projected=sum(p.stat().st_size for _,p in files(root))
    if limit and projected>limit:raise ValueError(('Size limit',projected))
    if shutil.disk_usage(output.parent).free<projected+reserve:raise ValueError('Insufficient free space')
    with TemporaryDirectory(dir=output.parent,prefix='Checking-')as folder:
        target=Path(folder)/output.name
        listing=write_zip(root,target)
        if limit and target.stat().st_size>limit:raise ValueError('Archive exceeded size limit')
        stamp('Archive',target.stat().st_size,'bytes, checking every member')
        if readback(target,listing)!=projected:raise ValueError('Recovered size mismatch')
        with target.open('rb')as stream:sha=digest(stream)
        if output.exists()or output.is_symlink():raise FileExistsError(output)
        target.rename(output)
        stamp('Verified',sha,output.name)
    return sha

