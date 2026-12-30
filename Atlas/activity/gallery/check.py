"""Verify the hosted folder and the self-contained edition without a network."""
from pathlib import Path
import argparse,subprocess,tempfile,os,shutil,sys
from concurrent.futures import ThreadPoolExecutor
chrome=Path('/Applications/Google Chrome.app/Contents/MacOS/Google Chrome')
cli=argparse.ArgumentParser()
cli.add_argument('work',type=Path)
cli.add_argument('html',type=Path)
args=cli.parse_args()
path=args.work
html=args.html
version='portable' if 'gallery.html'!=html.name else 'site'
js="""
<script>
window.addEventListener('load',async()=>{
 try{
 const pass=(v,msg)=>{if(!v)throw Error(msg)};
 function fits(){
   pass(document.documentElement.scrollWidth<=innerWidth+1,'overflow '+innerWidth+' / '+document.documentElement.scrollWidth);
   pass(!viewer.open||viewer.scrollWidth<=viewer.clientWidth+2,'dialog overflow');
 }
 pass(index.length>10&&list.length>index.length,'gallery empty');
 pass($('hero').naturalWidth>895,'hero image missing');
 fits();
 for(let v of list)pass(addr(v.key)&&addr(v.key,true),'missing asset '+v.key);
 $('review').open=true;fits();
 pass($('progress').children.length===groups.length,'review coverage');
 for(const el of $('progress').children){
    const g=el.querySelector('.row').firstChild.textContent;
    const p=el.querySelector('progress');
    el.click();fits();
    pass(now.t.group===g&&chosen===g&&(!p.value||tiers[now.i].length>1),'review link '+g);
 }
 $('review').open=false;
 for(let g of groups){
    buttons[g].click();fits();
    pass(filtered.every(v=>v.t.group===g)&&$('shelf').children.length>0,'group '+g);
    $('byview').click();
    while(!$('load').hidden)$('load').click();
    pass(filtered.length===$('shelf').children.length,'view total '+g);
    $('shelf').lastElementChild.click();fits();
    pass(now.t.group===g&&$('title').textContent===now.t.name,'subject pick '+g);
    $('byname').click();
 }
 $('reset').click();$('query').value='swan';$('query').oninput();
 pass($('shelf').children.length===1,'swan query');
 $('shelf').firstElementChild.click();
 pass(now.t.code==='bird-swan','focus featured');
 $('next').click();pass(now.a===1&&$('hero').alt.includes('Swimming'),'next');
 $('prev').click();
 $('thumbs').children[2].click();pass(now.a===2,'thumb');
 $('prev').click();$('expand').click();
 pass(viewer.open&&$('full').alt===$('hero').alt,'single');
 fits();$('enlarge').click();pass($('single').classList.contains('zoom'),'zoom in');
 $('enlarge').click();$('twos').click();
 pass(viewer.open&&compareMode&&slots[0].key==='bird-swan-2','pair');
 let choose=$('dual').querySelectorAll('select')[1];
 const choice=views.find(v=>v[0].t.code==='stock-11')||views.at(-1);
 choose.value=choice[0].i;choose.onchange();
 pass(slots[1].key===choice[0].key,'change model');
 $('dual').children[1].querySelectorAll('button')[1].click();
 pass(slots[1].key===choice[1].key,'change comparison angle');fits();
 if(tiers.some(t=>t.length)){
    viewer.close();
    const levels=tiers.find(t=>t.length);
    feature(pictures[levels[0].i][0]);
    pass(!$('levels').hidden,'detail controls visible');
    $('tiers').lastElementChild.click();fits();
    pass(now===levels.at(-1)&&$('cost').textContent.includes('triangles'),'detail pick');
    $('compare').click();fits();
    pass(slots[0]===now&&slots[1]===levels[0],'close comparison');
    viewer.close();
    $('thumbs').firstElementChild.click();
    pass(!level(now),'back to photographs');
    const prior=historyView.find(Boolean);
    if(prior){
       feature(views[prior.i][0]);fits();
       pass(!$('revision').hidden,'comparison present');
       $('revision').click();fits();
       pass(slots[0]===prior&&slots[1]===now,'before / after match');
       pass($('dual').textContent.includes('Current design'),'matched labels');
       $('dual').children[1].querySelectorAll('button')[1].click();
       pass(!$('dual').textContent.includes('Current design'),'different angle');
       viewer.close();
       feature(prior);fits();
       pass($('detail').textContent.startsWith('Earlier model'),'earlier caption');
    }
    feature(lookup.get('bird-swan-2'));compare();
 }
 const count=index.filter(t=>t.pictures.some(([k])=>k===t.code+'-distance-0')).length;
 pass(count===compared&&$('totals').textContent===number(count)+' of '+number(index.length)+' with distance comparisons','progress');
 const note=innerWidth+' px, '+index.length+' subjects and '+list.length+' views, '+count+' comparisons';
 document.body.dataset.result='ok';
 if(self!==parent)parent.postMessage({passed:true,note},'*');
 else if(location.search!=='?pair'){viewer.close();document.body.replaceChildren(document.createTextNode(note))}
 }catch(e){
 const note=String(e)+' / '+String(e.stack).slice(0,240);
 document.body.replaceChildren(document.createTextNode(note));
 document.body.dataset.result='error';
 if(self!==parent)parent.postMessage({passed:false,note},'*');
 }
});
</script>
"""
with tempfile.TemporaryDirectory(dir=path,prefix='proof-')as base:
    f=Path(base)
    u=f/'verify.html'
    src=html.read_text()
    if version=='site':(f/'plates').symlink_to(html.parent/'plates',target_is_directory=True)
    u.write_text(src.replace('</body>',js+'</body>'))
    def view(s,w,h,label,check=False):
        case=s
        if w<500:
            p=f/(str(w)+label+'.html')
            p.write_text("""<!doctype html><meta charset="utf-8"><style>*{margin:0;border:0}iframe{display:block}</style>
<script>window.onmessage=e=>{if(e.source!==document.querySelector('iframe').contentWindow)return;
 if(!('passed' in e.data))return;
 document.body.textContent=e.data.note;document.body.dataset.result=e.data.passed?'ok':'error'};</script>
<iframe src="%s" width="%d" height="%d"></iframe>"""%(s,w,h))
            case=p.as_uri()
        dest=path/(version+'-'+label+str(w)+'.png')
        if not check:dest.unlink(missing_ok=True)
        params=['--headless','--no-first-run','--disable-gpu','--disable-extensions','--disable-sync',
            '--disable-component-update','--disable-background-networking','--disable-breakpad',
            '--disable-default-apps','--hide-scrollbars','--host-resolver-rules=MAP * ~NOTFOUND',
            '--metrics-recording-only','--no-default-browser-check','--user-data-dir='+str(f/('temp'+label+str(w))),
            '--window-size='+str(max(500,w))+','+str(h),'--virtual-time-budget=7500',
            '--dump-dom'if check else '--screenshot='+str(dest)]
        with (path/'gallery-browser.log').open('ab')as log:
            r=subprocess.run([chrome,*params,case],stdout=subprocess.PIPE,stderr=log,timeout=85)
        if r.returncode:raise RuntimeError(f'Gallery test {label} at {w} exited with {r.returncode}')
        if check:
            b=r.stdout.decode('utf-8','replace')
            if 'data-result="ok"'not in b:raise RuntimeError(('Interaction failed',b[-500:]))
            print(version, b.split('data-result="ok"')[-1][:94],flush=True)
        elif not dest.is_file():raise RuntimeError(dest)
    def test(dims):
        w,h=dims
        view(u.as_uri(),w,h,'test',True)
        if w in (1340,394):view(html.as_uri(),w,h,'page')
        if w in (1340,):view(u.as_uri()+'?pair',w,h,'pair')
    sizes=[(1340,985),(394,874),(768,1040),(320,690),(957,920)]
    if version=='portable':sizes=sizes[:2]
    with ThreadPoolExecutor(max_workers=2)as pool:list(pool.map(test,sizes))

