"""Verify the published 40 m frames, using only Python and Pillow."""
from pathlib import Path
import argparse,hashlib,json,struct
from PIL import Image

def checked_digest(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f,'sha256').hexdigest()

def inspect(pack):
    far=pack/'Far.dtm'
    with far.open('rb') as f:
        magic,west,south,spacing,w,h=struct.unpack('<8s5i',f.read(28))
    if magic!=b'OSXCFAR1' or spacing!=50 or far.stat().st_size!=28+w*h*2:
        raise ValueError('Unexpected outer terrain format')
    width,height=(w-1)*spacing//40,(h-1)*spacing//40
    east,north=west+width*40,south+height*40
    if 40*width!=(w-1)*spacing or 40*height!=(h-1)*spacing or min(width,height)<1 or max(width,height)>16384:
        raise ValueError('Unexpected horizon grid')
    # Bound the two local images by the accepted grid and GPU limit.
    Image.MAX_IMAGE_PIXELS=max(Image.MAX_IMAGE_PIXELS or 0,width*height)
    tests=[
        ('Solent',467000,92000,True),('Lasham',467000,144000,False),
        ('Severn estuary',349000,184000,True),('English Channel',505000,74000,True),
        ('Oxford',451000,205000,False),('London',530000,181000,False),
        ('Isle of Wight',450000,88500,False),('Outer Thames',634000,210000,True),
        ('The Wash',557000,342000,True)]
    checks={}
    assets={}
    for k in ['Horizon.jpg','Water.png']:
        path=pack/k
        assets[k]={'size':path.stat().st_size,'sha256':checked_digest(path)}
        with Image.open(path) as im:
            if im.mode!='RGB' or im.size!=(width,height) or im.format!=('PNG' if k=='Water.png' else 'JPEG'):
                raise ValueError('Invalid '+k)
            im.load()
            if k=='Water.png':
                for place,x,y,sea in tests:
                    if not west<=x<east or not south<y<=north:continue
                    r,g,b=im.getpixel(((x-west)//40,(north-y)//40))
                    if r!=g or r!=b or (r<200 if sea else r>10):
                        raise ValueError('Water sample outside expected range at '+place)
                    checks[place]=r
                if len(checks)<2:
                    raise ValueError('Expected the southern England region')
    return assets,checks

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('pack',type=Path)
    p.add_argument('report',type=Path,help='Directory with imagery-validation.json')
    args=p.parse_args()
    report=json.loads((args.report/'imagery-validation.json').read_text())
    assets,checks=inspect(args.pack)
    if assets!=report['assets'] or checks!=report['water_checks']:
        raise ValueError('Different scenery version or damaged imagery')
    print('Verified both background frames and',len(checks),'land and coastal checks')
