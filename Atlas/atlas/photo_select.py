"""Select complementary clear scenes for the two independent seasons in Britain.
Input catalogue lists from britain/imagery/search.py. Rebuilds are pinned via the emitted text files.
"""
from pathlib import Path
import collections,sys,json,datetime
def read(file):return [s.split()[0]for s in Path(file).read_text().splitlines()if s.startswith('S2')]
def day(n):return datetime.datetime.strptime(n[10:18],'%Y%m%d').timetuple().tm_yday
def main(stac):
    base=list(dict.fromkeys(read('satellite/seasonal-scenes.txt')+read('britain/imagery/selected.txt')))
    groups=collections.defaultdict(dict);freq=collections.Counter()
    for path in stac:
        for f in sorted(Path(path).glob('20??.json')):
            for n,box,c,b in json.load(open(f)):
                if not(0<=c<=8.5 and 0<=b<62):continue
                groups[n[4:9]][n]=c+.151*b
                if b<20:freq[n[10:18]]+=1
    wanted=collections.defaultdict(list)
    for n in base:wanted[n[4:9]].append(n)
    new=[]
    for t in sorted(wanted):
        choices=groups[t]
        for target,start,end,count in [(140,107,166,2),(209,167,260,2)]:
            owned=[k for k in wanted[t]if start<=day(k)<=end]
            def score(k):
                return choices.get(k,7)+.101*abs(day(k)-target)-min(1.5,.13*freq[k[10:18]])-(.8 if k in owned else 0)
            rank=sorted((k for k in choices if start<=day(k)<=end),key=score)
            n=0
            for cand in rank:
                if cand[10:18]in [x[10:18]for x in owned]:continue
                if len(owned)>=count and min(score(x)for x in owned)<score(cand)+2.5:break
                new.append((len(owned),n,score(cand),cand));n+=1;owned.append(cand)
                if n==2:break
            if not owned:print('gap',t,target)
    # Fill the south and west first so adjoining areas can be processed together.
    adds=[v[3]for v in sorted(new,key=lambda k:(k[0]>0,k[3][6]=='V',k[3][4:9],k[2]))]
    assert not set(adds)&set(base)
    print('existing',len(base),'new',len(adds),'dates',[str(t)for t in collections.Counter(n[10:18]for n in adds).most_common(10)])
    Path('atlas/extra.txt').write_text('\n'.join(adds)+'\n')
    Path('atlas/photos.txt').write_text('\n'.join(base+adds)+'\n')
if __name__=='__main__':main(sys.argv[1:])
