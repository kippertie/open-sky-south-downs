'use strict';
const index=%%CATALOGUE%%;
const plates=%%PLATES%%;
const $=id=>document.getElementById(id);
const tag=(what,style,text)=>{
 const node=document.createElement(what);
 if(style)node.className=style;
 if(text!=null)node.textContent=text;
 return node;
};
const button=(style,text,fn,label)=>{
 const b=tag('button',style,text);
 b.type='button';b.onclick=fn;
 if(label)b.setAttribute('aria-label',label);
 return b;
};
const pressed=(b,on)=>b.setAttribute('aria-pressed',String(Boolean(on)));
const addr=(key,small=false)=>plates[small&&('mini-'+key in plates)?'mini-'+key:key];
const number=v=>v.toLocaleString('en-GB');
const wrap=(x,len)=>(x%len+len)%len;
const pad=n=>String(n).padStart(2,'0');
const norm=s=>s.normalize('NFD').replace(/[\u0300-\u036F]/g,'').toLowerCase().replace(/[^a-z0-9]+/g,' ').trim();
const groups=[...new Set(index.map(x=>x.group))];
const list=index.flatMap((t,i)=>t.pictures.map(([key,label],a)=>({key,label,i,a,t})));
const lookup=new Map(list.map(v=>[v.key,v]));
const views=index.map(t=>t.pictures.map(([key])=>lookup.get(key)));
const level=v=>v.key.startsWith(v.t.code+'-distance-');
const previous=v=>v.key.endsWith('-previous');
const historyView=views.map(group=>group.find(previous));
const pictures=views.map(group=>group.filter(v=>!level(v)));
const tiers=views.map(group=>group.filter(level));
const buttons={};
const viewer=$('viewer');
const limit=48;
let chosen='Everything',many=false,filtered=[],shown=0;
let now=lookup.get(location.hash.slice(1))||list[0];
let compareMode=false,focusSide=1,slots=[];
$('models').textContent=number(index.length);
$('photos').textContent=number(list.length);
function photo(v,mini=false){
 const im=tag('img','photo');
 im.alt=v.t.name+' · '+v.label;
 im.loading='lazy';im.decoding='async';
 im.src=addr(v.key,mini);
 return im;
}
function changeImage(im,v){
 im.alt=v.t.name+' · '+v.label;
 im.src=addr(v.key);
}
function mark(){
 document.querySelectorAll('.card').forEach(b=>{
  const active=many?b.dataset.key===now.key:lookup.get(b.dataset.key).i===now.i;
  b.setAttribute('aria-current',String(active));
 });
}
function feature(v,jump=false,link=true){
 if(!v)return;
 const t=v.t;
 now=v;
 changeImage($('hero'),v);
 $('big').setAttribute('aria-label','Enlarge '+t.name+', '+v.label);
 $('family').textContent=t.group;
 $('serial').textContent=pad(index.filter(s=>s.group===t.group).indexOf(t)+1)+' / '+pad(index.filter(s=>s.group===t.group).length);
 $('plate').textContent='No. '+String(v.i+1).padStart(3,'0');
 $('title').textContent=t.name;
 $('spec').replaceChildren();
 if(t.group==='Birds')$('spec').append(tag('em','',t.note));else $('spec').textContent=t.note;
 if(t.unit)$('spec').append(document.createTextNode((t.note?'  ·  ':'')+t.unit));
 $('detail').textContent=t.detail;
 $('detail').hidden=!t.detail;
 const layers=tiers[v.i],angles=pictures[v.i],inspection=level(v);
 $('levels').hidden=!layers.length;
 $('revision').hidden=!historyView[v.i];
 if(previous(v)){
   $('detail').textContent='Earlier model, shown for comparison. Use “See before and after” to put the two designs side by side.';
   $('detail').hidden=false;
 }
 $('pose').textContent=inspection?'Same angle and scale':v.label;
 $('angle').textContent=inspection?'Detail comparison':(v.a+1)+' of '+angles.length;
 $('cost').textContent=inspection?v.label.split(' · ')[1]:(v.a===0&&layers.length?layers[0].label.split(' · ')[1]:(previous(v)?'Earlier model':'First view'));
 if(inspection){
  $('detail').textContent='Compare the outline and proportions as the simulator switches models. The distant versions are enlarged here so you can see what changes.';
  $('detail').hidden=false;
 }
 const tray=$('thumbs');
 const focused=tray.contains(document.activeElement);
 if(tray.dataset.key!==t.code){
  tray.replaceChildren();tray.dataset.key=t.code;
  $('tiers').replaceChildren();
  for(const x of layers){
   const b=button('tier',x.label.split(' · ')[0],()=>feature(x),x.label);
   b.title=x.label;
   $('tiers').append(b);
  }
  for(const x of angles){
   const b=button(previous(x)?'thumb past':'thumb','',()=>feature(x),x.label);
   b.title=x.label;
   b.append(photo(x,true));
   tray.append(b);
  }
 }
 Array.from(tray.children).forEach((b,i)=>pressed(b,v.a===i));
 Array.from($('tiers').children).forEach((b,i)=>pressed(b,inspection?layers[i]===v:v.a===0&&i===0));
 if(focused&&tray.children[v.a])tray.children[v.a].focus({preventScroll:true});
 $('accessible').textContent=t.name+' · '+v.label;
 mark();
 if(viewer.open&&!compareMode)single();
 if(link){
  try{history.replaceState(null,'','#'+v.key)}catch{}
 }
 if(jump){
  const top=$('feature').getBoundingClientRect().top+scrollY;
  scrollTo({top:Math.max(0,top-15),behavior:'instant'});
  $('big').focus({preventScroll:true});
 }
}
function navigate(delta){
 // Browse angles first, then move to the next matching subject.
 const lane=filtered.some(v=>v.i===now.i)?filtered:list;
 const i=lane.indexOf(now);
 if(i<0)feature(lane[delta<0?lane.length-1:0]);
 else feature(lane[wrap(i+delta,lane.length)]);
}
function openLarge(v){
 if(v)feature(v);
 compareMode=false;single();
 if(!viewer.open)viewer.showModal();
 $('dismiss').focus({preventScroll:true});
}
function single(){
 $('viewerTitle').replaceChildren(document.createTextNode(now.t.name),tag('span','',now.label));
 $('single').hidden=false;$('dual').hidden=true;$('controls').hidden=false;
 $('single').classList.remove('zoom');$('enlarge').setAttribute('aria-label','Zoom in');
 changeImage($('full'),now);
}
function setZoom(e){
 const holder=$('single'),img=$('full');
 const r=img.getBoundingClientRect();
 const x=e.detail?(e.clientX-r.left)/r.width:.5;
 const y=e.detail?(e.clientY-r.top)/r.height:.5;
 const more=holder.classList.toggle('zoom');
 $('enlarge').setAttribute('aria-label',more?'Zoom out':'Zoom in');
 if(more){
   holder.scrollLeft=img.offsetWidth*x-holder.clientWidth*.5;
   holder.scrollTop=img.offsetHeight*y-holder.clientHeight*.5;
 }
}
function compare(pair=false){
 compareMode=true;
 const changes=historyView[now.i]&&(pair===true||previous(now));
 $('viewerTitle').textContent=changes?'Before and after':'Compare models';
 $('single').hidden=true;$('controls').hidden=true;$('dual').hidden=false;
 const detail=tiers[now.i];
 const next=level(now)?(now===detail[0]?detail.at(-1):detail[0]):
     views[now.i].length>1?views[now.i][(now.a+1)%views[now.i].length]:views[(now.i+1)%views.length][0];
 slots=changes?[historyView[now.i],views[now.i][0]]:[now,next];focusSide=1;
 const dual=$('dual');dual.replaceChildren();
 for(let j=0;j<2;j++){
   const box=tag('section','choice');
   const sel=tag('select');sel.setAttribute('aria-label',(j?'Second':'First')+' model');
   const pic=photo(slots[j]);
   pic.loading='eager';
   for(const label of groups){
     const opt=tag('optgroup');opt.label=label;
     index.forEach((m,i)=>{if(m.group===label){const q=tag('option','',m.name);q.value=i;opt.append(q)}});
     sel.append(opt);
   }
   function set(v){
    slots[j]=v;sel.value=v.i;changeImage(pic,v);
    const matched=historyView[slots[0].i]===slots[0]&&slots[1]===views[slots[0].i][0];
    const panes=dual.querySelectorAll('.choice .row span');
    for(let side=0;side<panes.length;side++){
        const item=slots[side];
        panes[side].textContent=matched?(side?'Current design':'Earlier design'):
            item.label+' · '+(item.a+1)+' / '+item.t.pictures.length;
    }
    $('viewerTitle').textContent=matched?'Before and after':'Compare models';
   }
   const controls=tag('div','row');
   const label=tag('span');
   const prev=button('circle','←',()=>cycle(-1),'Previous angle of '+(j?'second':'first')+' model');
   const next=button('circle','→',()=>cycle(1),'Next angle of '+(j?'second':'first')+' model');
   function cycle(add){let v=slots[j];set(views[v.i][wrap(v.a+add,v.t.pictures.length)])}
   controls.append(prev,label,next);box.append(sel,pic,controls);dual.append(box);
   box.addEventListener('focusin',()=>focusSide=j);
   sel.onchange=()=>set(views[Number(sel.value)][0]);
   set(slots[j]);
 }
 if(!viewer.open)viewer.showModal();
 $('dismiss').focus({preventScroll:true});
}
function card(v){
 let b=button('card','',()=>feature(v,true));
 b.dataset.key=v.key;
 const f=tag('figure');
 f.append(photo(v,true));
 if(!many&&v.t.pictures.length>1){
  const badge=tag('span','number');
  badge.innerHTML='<svg width="15" height="15" class="stroke" aria-hidden="true"><use href="#stack"/></svg>';
  badge.append(document.createTextNode(v.t.pictures.length));f.append(badge);
 }
 b.append(f,tag('span','name',v.t.name),tag('span','info',many?v.label:v.t.group+(v.t.unit?'  ·  '+v.t.unit:'')));
 b.setAttribute('aria-label',v.t.name+', '+(many?v.label:v.t.pictures.length+' views'));
 return b;
}
function addPage(){
 const frag=document.createDocumentFragment();
 const cards=many?filtered:filtered.filter((v,i,a)=>i===0||a[i-1].i!==v.i);
 const n=Math.min(shown+limit,cards.length);
 for(;shown<n;shown++)frag.append(card(cards[shown]));
 $('shelf').append(frag);
 $('load').hidden=shown>=cards.length;
 $('load').textContent='Show '+number(Math.min(cards.length-shown,limit))+' more';
 $('empty').hidden=cards.length>0;
 const total=cards.length;
 $('hits').textContent=number(total)+' '+(many?'view':'subject')+(total===1?'':'s');
 $('hits').hidden=!norm($('query').value);
 mark();
}
function refresh(){
 const q=norm($('query').value);
 const terms=q?q.split(' '):[];
 filtered=list.filter(v=>{
  if(chosen!=='Everything'&&v.t.group!==chosen)return false;
  if(!terms.length)return true;
  const s=norm([v.t.name,v.t.note,v.t.group,v.label,v.t.detail,v.t.find].join(' '));
  return terms.every(w=>s.includes(w));
 });
 $('shelf').replaceChildren();shown=0;
 pressed($('byname'),!many);pressed($('byview'),many);
 Object.entries(buttons).forEach(([k,b])=>{
   pressed(b,k===chosen);
   b.querySelector('small').textContent=number((many?list:index).filter(x=>k==='Everything'||(many?x.t:x).group===k).length);
 });
 addPage();
}
for(const k of ['Everything',...groups]){
 let b=button('chip',k,()=>{chosen=k;refresh()});
 b.append(tag('small'));$('categories').append(b);buttons[k]=b;
}
// The count reflects pictures in this edition. A review is a check of
// the original gallery and a subsequent change or inspection, not a
// promise that every distant model looks identical at studio scale.
const compared=tiers.reduce((n,t)=>n+(t.length>1),0);
$('totals').textContent=number(compared)+' of '+number(index.length)+' with distance comparisons';
$('scope').textContent='Each of the 223 original subjects has had an initial visual review. These bars count the subjects you can now compare at the same angle from close to far. New models count too. Select a collection to inspect it.';
for(const g of groups){
 const ids=index.map((t,i)=>t.group===g?i:-1).filter(i=>i>=0);
 const n=ids.filter(i=>tiers[i].length>1).length;
 const b=button('','',()=>{
   $('query').value='';many=false;chosen=g;refresh();
   const v=ids.find(i=>tiers[i].length>1)??ids[0];
   feature(pictures[v][0],true);
 },g+', '+n+' of '+ids.length+' with distance comparisons');
 const row=tag('span','row');
 row.append(tag('span','',g),tag('span','',number(n)+' / '+number(ids.length)));
 const p=tag('progress');p.max=ids.length;p.value=n;
 p.setAttribute('aria-label',g+' distance comparisons');
 b.append(row,p);$('progress').append(b);
}
$('query').oninput=refresh;
$('reset').onclick=()=>{$('query').value='';chosen='Everything';refresh()};
$('byname').onclick=()=>{many=false;refresh()};
$('byview').onclick=()=>{many=true;refresh()};
$('load').onclick=()=>{const i=shown;addPage();$('shelf').children[i]?.focus({preventScroll:true})};
$('big').onclick=$('expand').onclick=()=>openLarge();
$('prev').onclick=$('earlier').onclick=()=>navigate(-1);
$('next').onclick=$('later').onclick=()=>navigate(1);
$('revision').onclick=()=>compare(true);
$('compare').onclick=$('twos').onclick=()=>compare();
$('dismiss').onclick=()=>viewer.close();
viewer.onclose=()=>{compareMode=false;$('dual').replaceChildren()};
viewer.addEventListener('click',e=>{
 if(e.target!==viewer)return;
 let r=viewer.getBoundingClientRect();
 if(e.clientX<r.left||e.clientX>r.right||e.clientY<r.top||e.clientY>r.bottom)viewer.close();
});
$('enlarge').onclick=setZoom;
document.addEventListener('keydown',e=>{
 if(e.target.closest('select,input')||e.altKey||e.ctrlKey||e.metaKey)return;
 if(e.key==='ArrowRight'||e.key==='ArrowLeft'){
   if($('single').classList.contains('zoom')&&viewer.open&&!compareMode)return;
   e.preventDefault();const up=e.key==='ArrowRight';
   if(compareMode&&viewer.open)$('dual').children[focusSide]?.querySelectorAll('button')[up?1:0].click();
   else navigate(up?1:-1);
 }
 if(e.key==='/'&&!viewer.open){e.preventDefault();$('query').focus()}
});
for(const area of [$('big'),$('single')]){
 let start=null;
 area.addEventListener('touchstart',e=>{start=e.touches.length===1?e.touches[0]:null},{passive:true});
 area.addEventListener('touchend',e=>{
   if(!start||area.classList.contains('zoom'))return;
   const end=e.changedTouches[0],dx=end.clientX-start.clientX,dy=end.clientY-start.clientY;
   start=null;
   if(Math.abs(dx)>53&&Math.abs(dx)>Math.abs(dy)*1.5){
    if(e.cancelable)e.preventDefault();navigate(dx<0?1:-1);
   }
 },{passive:false});
}
addEventListener('hashchange',()=>{const v=lookup.get(location.hash.slice(1));if(v)feature(v,true,false)});
refresh();feature(now,false,false);

