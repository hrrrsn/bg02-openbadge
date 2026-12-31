/* What is on the badge: storage, the gallery and the settings pane. */
async function refresh(){
 try{await readInfo(info?9000:2500);await readList();opts=[...(await ob(OB.get)).slice(1)]}
 catch(e){if(!e.timeout||info)throw e
  info=null;items=[];opts=[];free=await request(32,4)}
 render()
}
async function edit(fn){try{await fn()}catch(e){if(e.status===3)await refresh();throw e}await refresh()}

/* ---------- Thumbnails: read once from the badge, then kept in this browser ---------- */
const memo=new Map()
function thumb(key){if(!memo.has(key))try{const s=localStorage.getItem(key);if(s)memo.set(key,s)}catch{}return memo.get(key)}
function keep(key,jpeg){
 const url='data:image/jpeg;base64,'+btoa(Array.from(jpeg,b=>String.fromCharCode(b)).join(''));memo.set(key,url)
 try{localStorage.setItem(key,url)}catch{try{Object.keys(localStorage).filter(k=>k.startsWith('t:')).forEach(k=>localStorage.removeItem(k))}catch{}}
}
async function read(i,off,len){
 const at=info.seq
 for(let tries=0;;tries++)try{return (await ob(OB.read,join(be(at),bytes(i),be(off),bytes(len>>8,len,notify)),2500)).slice(5)}
 catch(e){if(!e.timeout||tries>2)throw e;notify=20}
}
async function readRange(i,off,len){const parts=[];for(let n=0;n<len;){while(busy)await sleep(100);if(!ready)throw Error('Disconnected');const p=await read(i,off+n,Math.min(480,len-n));parts.push(p);n+=p.length}return join(...parts)}
let loading=false
async function loadThumbs(){
 if(loading||!info)return;loading=true
 try{for(let i;ready&&(i=items.findIndex(t=>!thumb(t.key)&&!t.failed))>=0;){
  const t=items[i],at=info.seq
  try{
   let off=0,len=t.len
   if(t.kind===1){ // first MJPEG frame of the clip
    const head=await readRange(i,0,Math.min(480,t.len));let j=0
    while(j+10<head.length&&!(head[j]===48&&head[j+1]===48&&head[j+2]===100&&(head[j+3]===99||head[j+3]===98)&&head[j+8]===255&&head[j+9]===216))j++
    if(j+10>=head.length)throw Error('no frame');off=j+8;len=head[j+4]|head[j+5]<<8|head[j+6]<<16
   }
   if(len>120000)throw Error('too big')
   const jpeg=await readRange(i,off,len)
   if(info.seq===at&&items[i]===t){keep(t.key,jpeg);render()}
  }catch(e){if(e.status===3)await refresh().catch(()=>{});else t.failed=true}
 }}finally{loading=false}
}

/* ---------- Drawing ---------- */
function storage(p){
 if(!info)return
 const used=info.capacity-info.free,plus=p.need,pc=n=>100*n/info.capacity+'%',fits=plus<=info.free&&!p.big.length
 $('used').style.width=pc(used);$('plus').style.width=pc(Math.min(plus,info.free));$('plus').className=fits?'':'over'
 $('kUsed').textContent='Used '+kib(used);$('kPlus').textContent=(p.good.length>1?'These '+p.good.length+' files ':'This file ')+kib(plus);$('kPlus').hidden=!plus
 $('kFree').textContent=(fits&&plus?'Free after sending ':'Free ')+kib(info.free-(fits?plus:0))+' of '+kib(info.capacity)
 $('gap').hidden=!info.free||free>=Math.min(info.free,LIMIT)
 $('gap').textContent=info.count>=info.max?'All '+info.max+' places are used.':'A file must fit in one piece. The biggest free piece is '+kib(free)+'.'
}
const el=(name,props={},...kids)=>{const e=Object.assign(document.createElement(name),props);e.append(...kids);return e}
const icon=d=>{const s=document.createElementNS('http://www.w3.org/2000/svg','svg'),p=document.createElementNS('http://www.w3.org/2000/svg','path');s.setAttribute('viewBox','0 0 16 16');p.setAttribute('d',d);s.append(p);return s}
const ICON={left:'M10 3 5 8l5 5',right:'m6 3 5 5-5 5',bin:'M3 4.5h10M6.5 4V2.5h3V4M4.5 4.5l.6 9h5.8l.6-9'}
function render(){
 frame();firmware()
 if(!info)return update()
 $('slots').textContent=info.count+' of '+info.max
 $('gHint').textContent=items.length?'Drag to change the order. The badge shows them in this order.':'Nothing here yet. Choose some pictures and send them.'
 $('items').replaceChildren(...items.map((t,i)=>{
  const url=thumb(t.key),pic=el('div',{className:'pic'}),acts=el('div',{className:'acts'})
  if(url)pic.style.backgroundImage='url('+url+')';else pic.textContent=t.failed?'No preview':'Loading…'
  const b=(shape,label,fn,end)=>{const x=el('button',{ariaLabel:label+' item '+(i+1),title:label,onclick:fn},icon(ICON[shape]));if(end)x.dataset.end='1';acts.append(x);return x}
  b('left','Move earlier',()=>move(i,i-1),i===0)
  b('bin','Delete',()=>confirm('Delete item '+(i+1)+' from the badge?')&&run(async()=>{await edit(()=>ob(OB.del,join(seq(),bytes(i))));note('Deleted.')})).className='del'
  b('right','Move later',()=>move(i,i+1),i===items.length-1)
  const li=el('li',{draggable:true},pic,el('small',{textContent:i+1+(t.kind===1?'. Clip, ':'. ')+kib(t.alloc)}),acts)
  li.ondragstart=e=>{e.dataTransfer.setData('text/x-badge',i);li.className='drag'};li.ondragend=()=>li.className=''
  li.ondragover=e=>{if(e.dataTransfer.types.includes('text/x-badge')){e.preventDefault();li.className='over'}};li.ondragleave=()=>li.className=''
  li.ondrop=e=>{const from=e.dataTransfer.getData('text/x-badge');if(from!==''){e.preventDefault();e.stopPropagation();move(+from,i)}}
  return li}))
 if(!$('opts').contains(document.activeElement)||!$('opts').children.length)settings()
 const up=info.uptime,facts={Version:'OpenBadge '+info.version,Battery:info.battery+'%, '+(info.mv/1000).toFixed(2)+' V','Running for':up<3600?Math.floor(up/60)+' min':up<86400?Math.floor(up/3600)+' h '+Math.floor(up/60%60)+' min':Math.floor(up/86400)+' d '+Math.floor(up/3600%24)+' h'}
 $('about').replaceChildren(...Object.entries(facts).map(([k,v])=>el('div',{},el('dt',{textContent:k}),el('dd',{textContent:v}))))
 update();loadThumbs()
}
function move(from,to){if(from===to||to<0||to>=items.length)return
 run(async()=>{const o=items.map((_,i)=>i);o.splice(to,0,...o.splice(from,1));await edit(()=>ob(OB.order,join(seq(),bytes(...o))));note('Order saved.')})}

/* ---------- Settings: brightness is a slider, on/off is a switch, the rest are lists ---------- */
const OPTS=[['Brightness',['10%','30%','50%','70%','85%','100%']],['Bluetooth off when unused',['Never','After 10 minutes','After 30 minutes']],['Screen off after',['Never','20 seconds','1 minute','5 minutes']],['Slideshow',['Off','3 seconds','5 seconds','10 seconds','30 seconds','1 minute','5 minutes']],['Lock touch after 10 seconds',['Off','On']],['Shuffle the slideshow',['Off','On']]]
const OPT_ORDER=[0,3,5,2,1,4]
function settings(){
 $('opts').replaceChildren(...OPT_ORDER.flatMap(k=>{
  const [name,all]=OPTS[k]
  if(k>=opts.length||k===1&&info.api<4)return [] // was the volume of a speaker nothing uses
  const vals=k===3&&info.api<2?all.slice(1):all // API 1 had no off value
  let c,shown=''
  if(k===0){c=el('input',{type:'range',min:0,max:vals.length-1,step:1,value:opts[k]});shown=el('span',{textContent:vals[opts[k]]});c.oninput=()=>shown.textContent=vals[c.value]}
  else if(k>3)c=el('input',{type:'checkbox',className:'switch',checked:!!opts[k]})
  else{c=el('select');vals.forEach((v,i)=>c.add(new Option(v,i,false,i===opts[k])))}
  c.ariaLabel=name
  c.onchange=()=>run(async()=>{try{opts=[...(await ob(OB.set,bytes(k,k>3?+c.checked:+c.value))).slice(1)]}finally{if(info)settings()}note(name+': '+vals[opts[k]])})
  return el('label',{className:k===0?'wide':''},el('span',{textContent:name}),shown,c)}))
 update()
}
