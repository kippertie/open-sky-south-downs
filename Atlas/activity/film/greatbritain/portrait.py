"""Portrait edit of the clean 50 fps Great Britain master.

The panel elements below are crops from the same source frame. Layout,
camera framing and titles change. The actual controls and timing don't.
"""
import argparse
import bisect
import subprocess as sp
import tempfile
import time
from pathlib import Path
import cv2
import numpy as np
import finish
import titles

FPS = 50
WIDTH, HEIGHT = 1080, 1920

# Framing marks in 416x234 reference units. A pair follows movement across
# the original frame. Keep landmarks in view and lead the moving subjects.
FRAMING = dict(
    Daybreak=(289,192), Lasham=(232,210), Overhead=(226,171), HangarLawn=(270,190),
    Aerotow=(229,228), Climb=(228,212), Sussex=(255,205), AtlasDowns=(217,216),
    HampshireWide=(205,203), PiebaldOver=(177,207), Grain=(211,145), EarsMay=(198,202),
    EarsLate=(202,206), Bridle=(243,215), Kingsclere=(210,213), Slindon=(219,198),
    FlySUS=(190,197), LambournHigh=(208,196), Instrument=(207,209),
    M25Turn=(183,172), SouthEast=(206,176), AtlasChallockEdge=(202,217), Drax=(108,127),
    KirkbyOver=(175,168), WalkPenYFan=(232,216), BeaconsWide=(190,209),
    Coaster=(226,229), LlynRed=(195,220), Llyn=(210,182), Steam2=(222,211),
    AtlasDenbigh=(239,245), High=(227,266), Glen=(271,261), WalkLochaber=(230,209),
    Nevis=(252,224), Sails=(211,242), Windermere=(214,220), Kennet=(219,158),
    Swans=(225,214), CormorantSevern=(181,144), Cowes=(254,213),
    PilotRidge=(265,211), Updraft=(224,206), Edge=(164,180), Front=(219,209),
    Ceiling=(228,239), Towers=(248,244), CoastPilot=(251,222), Jurassic=(138,115),
    Durdlestone=(287,226), HorsePurbeckSea=(226,202), Corfe=(104,115),
    Catherine=(202,234), Brighstone=(189,150), Island=(162,171),
    AtlasTennyson=(159,166), Needles=(181,180), Afterglow=(81,297)
)


def view(frame, name, u):
    a,b = FRAMING[name]
    if name == 'Afterglow':
        # Accelerate across the dusk sky as the aircraft turns away.
        u = u * (.54 + .46*u*(2.-u)*.5 + .23*u)
    x = (a+(b-a)*u)*(2560./416.) - 405
    assert 0. <= x <= 1750.
    # Subpixel offsets keep slow pans free of one-pixel steps.
    return cv2.warpAffine(frame, np.array([[.75,0,x-.125],[0,.75,-.125]],np.float64),
                          (WIDTH,HEIGHT), flags=cv2.INTER_CUBIC|cv2.WARP_INVERSE_MAP,
                          borderMode=cv2.BORDER_REPLICATE)


class Sheet:
    """Recompose the controls at reading size in a 1080p phone frame."""
    def __init__(self, src, colour):
        self.source = src
        self.image = np.empty((HEIGHT,WIDTH,3),np.uint8)
        self.image[:] = colour

    def cut(self, region, x, y, width, height=None, radius=0):
        l,t,r,b = region
        ratio = 2560./1152
        i,j,k,n = [round(a*ratio) for a in region]
        if height is None:
            height = round(width*(b-t)/(r-l))
        assert 0 <= x <= WIDTH-width and 0 <= y <= HEIGHT-height, (region,x,y,width,height)
        content = cv2.resize(self.source[j:n,i:k],(width,height),interpolation=cv2.INTER_CUBIC)
        dest = self.image[y:y+height,x:x+width]
        if not radius:
            dest[:] = content
        else:
            d = radius
            dest[d:-d] = content[d:-d]
            dest[:d,d:-d] = content[:d,d:-d]
            dest[-d:,d:-d] = content[-d:,d:-d]
            for q,dy in ((slice(0,d),True),(slice(-d,None),False)):
                for p,dx in ((slice(0,d),True),(slice(-d,None),False)):
                    corner = np.arange(d,dtype=np.float32)+.5
                    dist = np.hypot(corner[:,None],corner)
                    a = np.clip(d+.5-dist,0,1)[::(-1 if dy else 1),::(-1 if dx else 1),None]
                    dest[q,p] = content[q,p]*a + dest[q,p]*(1-a)

    def divider(self, y):
        self.image[y:y+2,68:1012] = (62,55,41)


def task(frame):
    s = Sheet(frame, (33,24,11))
    c = s.cut
    c((145,57,280,87),56,65,443)
    c((900,128,1006,158),653,63,364)
    c((729,161,937,181),64,159,627)
    c((269,168,669,418),0,250,1080,675)
    # The layer and forecast hour change after closing the circuit.
    c((376,428,705,456),65,953,950)
    c((727,185,1007,399),117,1060,857)
    c((725,435,872,463),115,1739,441)
    c((879,555,1011,584),575,1738,411)
    c((147,519,550,538),87,1855,906)
    return s.image


def weather(frame, tick):
    s = Sheet(frame,(37,28,13))
    s.image[:222] = frame[49,572]
    c = s.cut
    # The setup pane collapses, followed by lift, a selected core, then
    # the vertical section. Preserve the original clock and view selector.
    compact = tick >= 244
    lift = tick >= 297
    section = tick >= 468
    c((105,20,240,57),46,82,395)
    c((305,20,486,54),478,80,553)
    x = 595 if section else 470
    c((x,65,x+478,365),0,222,1080)
    if lift and not section:
        c((16,72,261,104),73,919,910,117,23)
        c((36,374,141,405),53,1085,377,109,14)
        c((22,410,167,606),59,1211,408,550,20)
        # Mask the clipped midnight tick from the off-screen graph.
        s.image[1490:1533,420:472] = s.image[1490:1533,398:399]
        c((960,73,1134,351),518,1074,474,757,23)
    else:
        shift = 349 if section else 0
        if not compact:
            c((373,372,477,407),42,931,291)
            c((597,376,854,403),378,948,654)
            left = 338
            first,last = 679,983
        else:
            c((36,372,140,407),42,931+shift,291)
            c((259,376,521,403),378,948+shift,654)
            left = 0
            first,last = 495,827
        c((left+23,409,left+169,609),42,1052+shift,324,444)
        s.image[1274+shift:1307+shift,327:366] = s.image[1274+shift:1307+shift,310:311]
        c((first,409,last,609),366,1052+shift,672,444)
        s.divider(1268 if section else 1534)
        if not compact:
            c((22,143,331,222),76,1577,928,237,20)
        elif section:
            c((20,171,565,351),39,919,1002,330,20)
        else:
            c((921,372,1103,406),185,1630,710,132,19)
    return s.image


def compose(frame, entry, index):
    start = round(float(entry['start_s'])*FPS)
    stop = round(float(entry['end_s'])*FPS)
    name = entry['shot']
    if name == 'Briefing':
        return weather(frame, index-start)
    if name == 'Task':
        return task(frame)
    return view(frame,name,(index-start)/(stop-start-1))


def portrait_titles():
    out = [titles.HEADER.replace('PlayResX: 1920','PlayResX: 1080').replace('PlayResY: 1080','PlayResY: 1920')]

    def cue(start,finish,style,directives,words):
        depth = 1 if style == 'Shape' else 2
        out.append(f'Dialogue: {depth},{titles.timing(start)},{titles.timing(finish)},{style},,0,0,0,,'
                   + '{' + directives + '}' + words + '\n')

    def shade(a,b,y,alpha,tail):
        cue(a,b,'Shape',rf'\pos(-420,{y})\1a&H{alpha:02X}&\blur200\fad(680,{tail})\p1',
            'm 0 0 l 1920 0 1920 1660 0 1660 0 0')
    shade(0,5.38,857,194,840)
    shade(0,5.38,1044,184,840)
    cue(.42,5.12,'Serif', r'\an5\move(540,1226,540,1202)\fad(880,710)\fs181\shad2\blur0.42', 'Open Sky')
    cue(1.22,5.13,'Label',r'\an5\move(545,1392,545,1368)\fad(765,659)\fs49\fsp13\shad1', 'GREAT BRITAIN')
    shade(172.22,180,815,192,0)
    shade(172.22,180,1003,104,0)
    cue(172.86,179.62,'Shape',r'\pos(452,943)\fad(600,920)\1c&HAEDAED&\p1',titles.MARK)
    cue(173,179.61,'Serif', r'\an5\pos(540,1144)\fad(740,940)\fs159\shad2\blur0.42', 'Open Sky')
    cue(173.22,179.51,'Label',r'\an5\pos(545,1291)\fad(810,890)\fs48\fsp12\shad1','GREAT BRITAIN')
    for i,line in enumerate(['Based on Open Sky · South Downs by John Marchant',
                             'Map features © OpenStreetMap contributors',
                             'Contains OS data © Crown copyright and database right 2026',
                             'Original score created with Sound']):
        cue(173.46,179.47,'Credit',rf'\pos(540,{1496+i*52})\fad(780,860)\an5\shad1\fs37',line)
    return ''.join(out)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('clean',type=Path)
    p.add_argument('mix',type=Path)
    p.add_argument('output',type=Path)
    args = p.parse_args()
    output = args.output.resolve()
    if output.exists():
        raise FileExistsError(output)
    cuts = finish.locations()
    assert {c['shot'] for c in cuts} == set(FRAMING)|{'Briefing','Task'}
    expected = [round(float(c['start_s'])*FPS) for c in cuts]
    movie = finish.probe(args.clean)
    image, = [s for s in movie['streams'] if s['codec_type']=='video']
    assert (image['width'],image['height'],int(image['nb_frames'])) == (2560,1440,9000)
    assert image['color_space']=='bt709' and image['avg_frame_rate']=='50/1'
    assert not any(s['codec_type']=='audio' for s in movie['streams'])
    assert [ch['tags']['title'] for ch in movie['chapters']] == [c['title'] for c in cuts]
    cv2.setNumThreads(5)
    with tempfile.TemporaryDirectory(prefix='.portrait-',dir=output.parent) as work:
        tmp=Path(work)
        (tmp/'phone.ass').write_text(portrait_titles())
        tags=finish.metadata(tmp,cuts,'portrait',True)
        partial=tmp/'tall.mp4'
        ffmpeg=['ffmpeg','-nostdin','-v','error','-xerror','-n']
        src=ffmpeg+['-threads','5','-i',str(args.clean.resolve()),'-map','0:v:0','-filter_threads','3',
            '-vf','scale=in_color_matrix=bt709:in_range=tv:out_range=full,format=bgr24',
            '-f','rawvideo','-threads','3','pipe:1']
        filters=','.join(['scale=in_range=full:out_range=tv:out_color_matrix=bt709:flags=lanczos',
                   'format=yuv444p','ass=phone.ass','format=yuv420p',
                   'fade=t=in:st=0:d=0.34','fade=t=out:st=178.24:d=1.66',
                   'setparams=color_primaries=bt709:color_trc=bt709:colorspace=bt709:range=tv'])
        dst=ffmpeg+['-f','rawvideo','-s','1080x1920','-r','50','-pix_fmt','bgr24','-i','pipe:0',
            '-f','ffmetadata','-i',tags,'-i',str(args.mix.resolve()),
            '-map','0:v:0','-map','2:a:0','-map_metadata','1','-map_chapters','1',
            '-filter_threads','4','-vf',filters,'-af','volume=4.15dB','-ar','48000','-c:a','aac','-b:a','224k',
            '-c:v','libx264','-pix_fmt','yuv420p','-crf','16','-preset','medium','-profile:v','high','-threads','10',
            '-color_primaries','bt709','-color_trc','bt709','-colorspace','bt709','-g','100',
            '-force_key_frames',','.join(c['start_s'] for c in cuts),
            '-movflags','+faststart','-fps_mode','passthrough',str(partial)]
        with sp.Popen(src,stdout=sp.PIPE,cwd=tmp) as source, sp.Popen(dst,stdin=sp.PIPE,cwd=tmp) as sink:
            raw = np.empty((1440,2560,3),np.uint8)
            start=time.time()
            for i in range(9000):
                if source.stdout.readinto(raw) != raw.nbytes:
                    raise EOFError(f'Missing picture {i}')
                entry=cuts[bisect.bisect_right(expected,i)-1]
                if i in expected:
                    print(time.strftime('%H:%M:%S'),i,entry['shot'],round(i/max(.1,time.time()-start),1),'fps',flush=True)
                sink.stdin.write(memoryview(compose(raw,entry,i)))
            assert not source.stdout.read(1)
            sink.stdin.close()
            assert not source.wait() and not sink.wait()
        finish.verify(partial,cuts,'portrait',True)
        partial.rename(output)


if __name__ == '__main__':
    main()

