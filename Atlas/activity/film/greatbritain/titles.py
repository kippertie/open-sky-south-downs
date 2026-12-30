"""Titles for Open Sky – Great Britain at 16:9, in 1920 x 1080 design units."""
from pathlib import Path

HEADER = """[Script Info]
ScriptType: v4.00+
PlayResX: 1920
PlayResY: 1080
ScaledBorderAndShadow: yes
WrapStyle: 2
YCbCr Matrix: TV.709

[V4+ Styles]
Format: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding
Style: Label,Avenir Next,30,&H00C5E4F9,&H00C5E4F9,&H00253413,&HC0101616,-1,0,0,0,100,100,5,0,1,0,0,7,0,0,0,1
Style: Serif,Georgia,100,&H00F1F9FF,&H00F1F9FF,&H00203638,&H8E111719,0,0,0,0,100,100,0,0,1,0,0,7,0,0,0,1
Style: Credit,Avenir Next,24,&H00ECF1FC,&H00ECF1FC,&H00111B20,&H80000000,0,0,0,0,100,100,0,0,1,0,0,7,0,0,0,1
Style: Shape,Arial,24,&H002A1D10,&H002A1D10,&H00000000,&H00000000,0,0,0,0,100,100,0,0,1,0,0,7,0,0,0,1

[Events]
Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text
"""

MARK = ('m 0 16 l 82 11 85 5 88 2 91 5 94 11 176 16 168 21 94 22 91 60 '
        '107 65 106 68 90 67 88 72 86 67 70 68 69 65 85 60 82 22 8 21 0 16')


def timing(t):
    mins, sec = divmod(round(t*100), 6000)
    return f'0:{mins:02d}:{sec//100:02d}.{sec%100:02d}'


def artwork():
    rows = [HEADER]

    def add(start, end, layer, style, tags, value):
        rows.append(f'Dialogue: {layer},{timing(start)},{timing(end)},{style},,0,0,0,,'
                    + '{' + tags + '}' + value + '\n')

    # Overlapping, soft vignettes leave clear sky above the sailplane.
    def shade(start, end, delay, tail, boxes):
        for x, y, w, h, alpha, soft in boxes:
            add(start, end, 0, 'Shape',
                rf'\pos({x},{y})\fad({delay},{tail})\1a&H{alpha:02X}&\blur{soft}\p1',
                f'm 0 0 l {w} 0 {w} {h} 0 {h} 0 0')

    shade(0, 5.36, 660, 880, [(-360, 522, 1360, 820, 189, 194), (-242, 699, 1150, 744, 186, 156)])
    add(.42, 5.05, 2, 'Serif', r'\move(127,681,127,661)\fad(920,710)\fs133\shad2\blur0.4', 'Open Sky')
    add(1.41, 5.18, 2, 'Label', r'\move(137,852,137,836)\fad(740,690)\fs34\fsp9\shad1\blur0.32', 'GREAT BRITAIN')
    shade(172.32, 180, 1300, 0, [(-320, 346, 2560, 1100, 190, 165), (-320, 570, 2560, 1000, 151, 140)])
    add(172.90, 179.54, 2, 'Shape', r'\pos(872,481)\fad(820,910)\1c&HAEDAED&\p1', MARK)
    add(173.23, 179.61, 2, 'Serif', r'\pos(960,668)\fad(840,940)\an5\fs116\shad2\blur0.32', 'Open Sky')
    add(173.62, 179.51, 2, 'Label', r'\pos(963,779)\fad(800,870)\an5\fs34\fsp9\shad1\blur0.3', 'GREAT BRITAIN')
    add(173.78, 179.38, 2, 'Credit', r'\pos(960,950)\fad(600,840)\an5\shad1\fs25',
        'Based on Open Sky · South Downs by John Marchant     /     Map features © OpenStreetMap contributors')
    add(173.78, 179.38, 2, 'Credit', r'\pos(960,988)\fad(600,840)\an5\shad1\fs22',
        'Contains OS data © Crown copyright and database right 2026     /     Original score created with Sound')
    return ''.join(rows)


if __name__ == '__main__':
    Path('titles.ass').write_text(artwork(), encoding='utf8')

