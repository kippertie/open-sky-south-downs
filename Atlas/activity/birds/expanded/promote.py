#!/usr/bin/env python3
"""Install the verified expanded bird data and attribution notice."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import struct
from tempfile import NamedTemporaryFile

NOTICE='Bird-data-notice.txt'
LAYER='BirdsHabitat.bin'


def replace(directory,name,content):
    with NamedTemporaryFile(mode='wb',dir=directory,prefix='.'+name+'.',delete=False) as stage:
        temporary=Path(stage.name)
        try:
            stage.write(content)
            stage.flush()
            os.fchmod(stage.fileno(),0o644)
            os.fsync(stage.fileno())
            temporary.replace(directory/name)
        finally:
            temporary.unlink(missing_ok=True)


def promote(source,target):
    package=source/'Activity'
    payload=(package/LAYER).read_bytes()
    report=json.loads((source/'coverage.json').read_bytes())
    magic,count,width,species,months=struct.unpack_from('<8s4I',payload)
    digest=hashlib.sha256(payload).hexdigest()
    if (magic,count,width,species,months)!=(b'OSABRD01',report['anchors'],28,39,12):
        raise ValueError('Invalid expanded bird distribution')
    if digest!=report['sha256'] or len(payload)!=24+12*species+count*width:
        raise ValueError('Expanded bird distribution does not match its verified summary')
    notice=(Path(__file__).resolve().parents[1]/NOTICE).read_bytes()
    # The revised notice also credits all baseline sources. Publish it
    # first so the expanded asset always has the complete attribution.
    replace(target,NOTICE,notice)
    replace(target,LAYER,payload)
    print(target/NOTICE)
    print(target/LAYER,digest)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('source',type=Path)
    p.add_argument('target_activity',type=Path)
    promote(*vars(p.parse_args()).values())
