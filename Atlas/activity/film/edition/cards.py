"""Reprise the glider mark. Keep all pilot instruments free of captions."""
from pathlib import Path
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'greatbritain'))
from titles import MARK, HEADER, timing
sys.path.pop(0)

def lettering(cuts,tall,inserts=False):
    head=HEADER
    if tall:
        head=head.replace('PlayResX: 1920','PlayResX: 1080').replace('PlayResY: 1080','PlayResY: 1920')
    text=[head]
    def cue(a,b,style,tags,title):
        depth=0 if style=='Shape' else 1
        text.append(f'Dialogue: {depth},{timing(a)},{timing(b)},{style},,0,0,0,,'
                    +'{'+tags+'}'+title+'\n')
    def shade(a,b,x,y,w,h,opacity,blur,rise,fall):
        cue(a,b,'Shape',rf'\pos({x},{y})\fad({rise},{fall})\1a&H{opacity:02X}&\blur{blur}\p1',
            f'm 0 0 l {w} 0 {w} {h} 0 {h} 0 0')
    x,y,fs=(82,1610,51) if tall else (129,949,42)
    for c in cuts:
        if c.label=='Updraft':
            # The cockpit rose is small on phones. Pair each colour with
            # plain language while leaving the aircraft and rose clear.
            for left in (True,False):
                colour='FFDE98' if left else '85DAFF'
                x1=(285 if left else 795) if tall else (463 if left else 1457)
                y1=1530 if tall else 925
                shade(c.start,c.end,x1-214,y1-46,428,92,69,13,200,235)
                cue(c.start+.01,c.end-.01,'Label',rf'\pos({x1},{y1})\an5\fs{43 if tall else 39}\fsp3\1c&H{colour}&\shad1\fad(210,235)',
                    'SINKING AIR' if left else 'RISING AIR')
        if c.label!='Jurassic':continue
        shade(c.start,c.end,-262,y-132,825,482,158,132,320,310)
        for a,b,month in [(.06,1.24,'MAY'),(1.76,2.96,'SEPTEMBER')]:
            cue(c.start+a,c.start+b,'Label',rf'\pos({x},{y})\an4\fs{fs}\fsp6\shad1.5\blur0.35\fad(270,270)',month)
    if inserts:return ''.join(text)
    end=cuts[-1].end
    start=next(c.start for c in cuts if c.label=='EarsMay')
    if tall:
        shade(0,5.36,-420,857,1920,1660,194,200,680,840)
        shade(0,5.36,-420,1044,1920,1660,184,200,680,840)
        cue(.42,5.12,'Serif',r'\an5\move(540,1226,540,1202)\fad(880,710)\fs181\shad2\blur0.42','Open Sky')
        cue(1.22,5.13,'Label',r'\an5\move(545,1392,545,1368)\fad(765,659)\fs49\fsp13\shad1','GREAT BRITAIN')
    else:
        shade(0,5.36,-360,522,1360,820,189,194,660,880)
        shade(0,5.36,-242,699,1150,744,186,156,660,880)
        cue(.42,5.05,'Serif',r'\move(127,681,127,661)\fad(920,710)\fs133\shad2\blur0.4','Open Sky')
        cue(1.41,5.18,'Label',r'\move(137,852,137,836)\fad(740,690)\fs34\fsp9\shad1\blur0.32','GREAT BRITAIN')

    # Short month captions with the same baseline. Leave the reveal clear.
    x,y,fs=(82,1610,51) if tall else (129,949,42)
    shade(start,start+4.5,-262,y-132,825,482,156,132,410,400)
    for a,b,month in [(.12,1.87,'MAY'),(2.64,4.41,'SEPTEMBER')]:
        cue(start+a,start+b,'Label',rf'\pos({x},{y})\an4\fs{fs}\fsp6\shad1.5\blur0.35\fad(430,420)',month)
    credit=['Based on Open Sky · South Downs by John Marchant',
            'Map features © OpenStreetMap contributors',
            'Contains OS data © Crown copyright and database right 2026',
            'Original score created with Sound']
    if tall:
        shade(end-7.67,end,-420,815,1920,1660,192,200,1050,0)
        shade(end-7.67,end,-420,1003,1920,1660,104,200,1050,0)
        cue(end-7.14,end-.38,'Shape',r'\pos(452,943)\fad(600,920)\1c&HAEDAED&\p1',MARK)
        cue(end-7,end-.39,'Serif',r'\an5\pos(540,1144)\fad(740,940)\fs159\shad2\blur0.42','Open Sky')
        cue(end-6.78,end-.49,'Label',r'\an5\pos(545,1291)\fad(810,890)\fs48\fsp12\shad1','GREAT BRITAIN')
        for i,line in enumerate(credit):
            cue(end-6.54,end-.53,'Credit',rf'\pos(540,{1496+i*52})\fad(780,860)\an5\shad1\fs{36 if i!=2 else 34}',line)
    else:
        shade(end-7.68,end,-320,346,2560,1100,190,165,1300,0)
        shade(end-7.68,end,-320,570,2560,1000,151,140,1300,0)
        cue(end-7.10,end-.46,'Shape',r'\pos(872,481)\fad(820,910)\1c&HAEDAED&\p1',MARK)
        cue(end-6.77,end-.39,'Serif',r'\pos(960,668)\fad(840,940)\an5\fs116\shad2\blur0.32','Open Sky')
        cue(end-6.38,end-.49,'Label',r'\pos(963,779)\fad(800,870)\an5\fs34\fsp9\shad1\blur0.3','GREAT BRITAIN')
        for j in range(2):
            cue(end-6.22,end-.62,'Credit',rf'\pos(960,{950+38*j})\fad(600,840)\an5\shad1\fs{25-3*j}',
                '     /     '.join(credit[j*2:j*2+2]))
    return ''.join(text)
