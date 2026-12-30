"""Send full notices with each private set of simulator rushes."""
from pathlib import Path
import argparse
from story import BUILD,HERE,scan,cut,EXTENDED
from tourer import sequence,NAME

def list_chapters(cuts):
    text=[]
    for c in cuts:
        minutes,sec=divmod(c.clock*2,6000)
        text.append(f'{minutes}:{sec//100:02d}.{sec%100:02d}   {c.title}')
    return '\n'.join(text)

def notices(resources):
    parts=[]
    for label in ('Data-licences.txt','Motion credits.txt','Crew credits.txt','Hand credits.txt',
                  'Rights of way.txt','Regional credits.txt','Activity credits.txt',
                  'Air-data-notice.txt','Air-study-data-notice.txt','Bird-data-notice.txt',
                  'Open Sky licence.txt'):
        f=resources/('Activity' if 'notice' in label or label.startswith('Activity') else '')/label
        text=f.read_text().strip()
        assert text
        if label=='Data-licences.txt':assert BUILD in text[:120]
        parts.append(label+'\n\n'+text)
    return '\n\n'.join(parts)

BRITAIN=f"""Open Sky – Great Britain
Revised edition   /   4 minutes 40 seconds

A flight from Lasham, a tour of Britain and sunset over West Wight.
The cameras cut between simulated flights, seasons and times of day.
The flight controls, weather and planner use scripted inputs.

The 1440p master, vertical edition and smaller landscape copy have the
same score, flight sound and chapter timings. The clean 1440p print has
no added titles or sound. Each file plays at 50 frames per second.
The vertical camera opens above and below, with a tighter lens for
selected cockpit shots. Flight and weather information use a portrait layout.
The walk and the Jurassic Coast each show the same route in May and September.
The aircraft crossing and the walkers at the monument were staged in the simulator.
The Tennyson Monument is an interpretation of the historic granite cross.
Location reference from National Trust record MNA154704, grid SZ 32490 85324.
Height reference from Notes and Queries, 4 November 1911, page 367.

Original music and water ambience created with Sound. Flight audio and
pictures recorded in Open Sky Atlas for Mac. Private preview from build
280711 with selected shots from the {BUILD} development renderer. Please keep these credits with the film.
"""

GROB=f"""Open Sky – G-CHIG
First flight   /   54.62 seconds

The simulated Grob G 109 B leaves Lasham, climbs over Hampshire and
changes from powered flight to a glide. The remaining scenes visit the
South Downs, Black Mountains and West Wight. Filmed at 50 frames per
second in the {BUILD} development build. The soundtrack uses the simulated
engine and airflow, mixed for the cockpit and exterior camera positions.

The aircraft, instruments and performance are approximations. No real
flight footage or cockpit photographs are included. Private simulator
preview for recreation. Please keep these credits with the film.
"""

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('resources',type=Path)
    p.add_argument('destination',type=Path)
    p.add_argument('--tourer',action='store_true')
    a=p.parse_args()
    movie=NAME if a.tourer else EXTENDED
    assert (a.destination/(movie+'.mp4')).is_file()
    title,track,file=(GROB,sequence(scan([HERE/'tourer.list'])),NAME+' credits.txt') if a.tourer else (
        BRITAIN,cut(scan([HERE/'britain.list'])),'Credits and chapters.txt')
    finished=title+'\n'+list_chapters(track)+'\n\n'+notices(a.resources)+'\n'
    with (a.destination/file).open('x') as stream:stream.write(finished)

if __name__=='__main__':main()
