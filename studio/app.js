/* The page itself: connecting, sending, and which parts are shown. */
let busy=false,toastTimer
function say(s){$('msg').textContent=s??advice()}
function linkSay(s){$('linkMsg').textContent=s}
/* A popover, shown afresh each time so that it lies above the settings pane. */
function note(s){const t=$('toast');clearTimeout(toastTimer);t.hidePopover();t.textContent=s;t.showPopover();toastTimer=setTimeout(()=>t.hidePopover(),4000)}
const tell=e=>ready?note(e):linkSay(e)
async function run(fn,fail=tell){if(busy)return;busy=true;update();try{await fn()}catch(e){if(!e.quiet)fail(e.message)}finally{busy=false;update()}}

function update(){
 const p=plan(),n=p.good.length
 $('send').disabled=busy||!ready||p.wait||!n||p.over||p.big.length>0||n>p.slots
 $('send').textContent=n>1?'Send all '+n:'Send to badge'
 $('fit').hidden=p.wait||!(p.big.length||p.over)||p.slots<n||room()<16384;$('fit').textContent=p.good.length>1?'Make them fit':'Make it fit'
 for(const id of ['connect','bye','fw'])$(id).disabled=busy
 for(const id of ['quality','zoom','rate','fit'])$(id).disabled=locked
 $('file').disabled=locked||!ready
 document.querySelectorAll('#items button,#opts :is(select,input)').forEach(e=>e.disabled=busy||!ready||e.dataset.end==='1')
 $('rateRow').hidden=cur?.kind!==1;$('details').textContent=cur?.text&&!cur.dirty&&!cur.error?cur.text:''
 tray();frame();storage(p)
}
/* off: the welcome page. work: the bench, with the gallery beside it. */
function frame(){
 document.body.dataset.view=ready||drafts.length?'work':'off'
 $('stage').dataset.files=drafts.length?'some':'none'
 $('before').hidden=!!info;$('connect').hidden=$('shop').hidden=ready;$('gallery').hidden=!info
 $('status').hidden=$('bye').hidden=!ready;$('source').hidden=ready
 $('paneBtn').hidden=!(info||ready&&bundle||stage);$('opts').hidden=$('aboutBox').hidden=!info;$('paneTitle').textContent=info?'Settings':'Firmware'
 $('before').querySelector('h2').textContent=ready?'Older firmware':'Connect your badge'
 if(!ready)return
 $('device').replaceChildren(...info?[el('i'),info.battery+'%'+(info.charging?', charging':'')]:['Connected'])
 $('device').style.setProperty('--level',(info?info.battery:0)+'%');$('device').className=info?'cell'+(info.battery<=15?' low':''):''
 $('device').title=info?'Badge battery':'';$('room').textContent=kib(info?info.free:free)+' free'
}
function tray(){
 $('tray').hidden=!drafts.length
 $('tray').replaceChildren(...drafts.map((d,i)=>{
  const face=el('button',{className:'face',ariaLabel:'Edit '+d.file.name,title:d.error||d.file.name,onclick:()=>openDraft(d)})
  if(d.thumb)face.style.backgroundImage='url('+d.thumb+')'
  if(d===cur)face.ariaCurrent='true'
  const big=d.media&&size(d)>LIMIT
  return el('li',{className:d.error||big?'bad':d.dirty?'wait':''},face,el('button',{className:'x',textContent:'×',ariaLabel:'Remove '+d.file.name,disabled:locked,onclick:()=>dropDraft(d)}))
 }),el('li',{},el('label',{className:'more',htmlFor:'file',textContent:'+',title:'Add more files'})))
}

/* ---------- Editing the open file ---------- */
function recrop(){const d=cur;if(!d?.still||locked)return;stopPlay();draw(d.still,ctx,d.view);touch(d)}
$('zoom').oninput=e=>{if(cur){cur.view.z=+e.target.value;recrop()}}
$('screenView').onwheel=e=>{if(!cur?.still||locked)return;e.preventDefault();cur.view.z=Math.min(4,Math.max(+$('zoom').min,cur.view.z*Math.exp(-e.deltaY/500)));$('zoom').value=cur.view.z;recrop()}
$('screenView').onpointerdown=e=>{const d=cur;if(!d?.still||locked)return;e.target.setPointerCapture(e.pointerId);let px=e.clientX,py=e.clientY
 e.target.onpointermove=m=>{if(cur!==d)return;const [w,h]=side(d.still),k=Math.min(w,h)/d.view.z/e.target.clientWidth
  d.view.x-=(m.clientX-px)*k/w;d.view.y-=(m.clientY-py)*k/h;px=m.clientX;py=m.clientY;recrop()}
 e.target.onpointerup=e.target.onpointercancel=()=>{e.target.onpointermove=null}}
$('strip').onpointerdown=e=>{const d=cur;if(!d?.clip||locked)return;const box=$('strip').getBoundingClientRect(),at=m=>(m.clientX-box.left)/box.width*d.clip.dur
 const what=e.target.id==='h0'?'a':e.target.id==='h1'?'b':'m';if(what==='m'&&e.target.id!=='win')trim('m',at(e)-(d.clip.b-d.clip.a)/2)
 const off=at(e)-(what==='b'?d.clip.b:d.clip.a);$('strip').setPointerCapture(e.pointerId)
 $('strip').onpointermove=m=>cur===d&&trim(what,at(m)-off);$('strip').onpointerup=$('strip').onpointercancel=()=>{$('strip').onpointermove=null}}
for(const [id,k] of [['h0','a'],['h1','b']])$(id).onkeydown=e=>{const d={ArrowLeft:-1,ArrowDown:-1,ArrowRight:1,ArrowUp:1}[e.key];if(d&&cur?.clip){e.preventDefault();trim(k,cur.clip[k]+d*(e.shiftKey?1:.1))}}
$('rate').onchange=()=>{if(!cur)return;cur.fps=+$('rate').value;if(cur.clip){fixClip(cur);placeClip()}touch(cur,0)}
$('quality').oninput=e=>$('value').textContent=e.target.value+'%'
$('quality').onchange=()=>{if(!cur)return;cur.q=lastQ=+$('quality').value;touch(cur,0)}
$('file').onchange=e=>{addFiles(e.target.files);e.target.value=''}
const dropping=on=>$('stage').classList.toggle('over',on)
ondragover=e=>{e.preventDefault();dropping(ready&&e.dataTransfer.types.includes('Files'))};ondragleave=e=>{if(!e.relatedTarget)dropping(false)}
ondrop=e=>{e.preventDefault();dropping(false);if(!ready&&e.dataTransfer.files.length)linkSay('Connect your badge first, then add files.');else addFiles(e.dataTransfer.files)}
$('fit').onclick=()=>run(async()=>{locked=true;update();try{await shrink()}finally{locked=false;say()}},say)

/* ---------- Connecting ---------- */
function offline(){ready=false;tx=null;pending?.reject(Error('Disconnected'));info=null;items=[];free=0;$('opts').replaceChildren();if(!stage&&$('pane').open)$('pane').close();firmware();say();update()}
const choose=names=>{if(!navigator.bluetooth)throw Error('This browser cannot reach the badge. Open this page in Chrome or Edge.');return navigator.bluetooth.requestDevice({filters:names.map(namePrefix=>({namePrefix})),optionalServices:[uuid(1),RCSP]})}
$('connect').onclick=()=>run(async()=>{
 linkSay('')
 let chosen;try{chosen=dev=await choose(['LJ733','BG02','EC-BADGE'])}catch(e){if(e.name==='NotFoundError')throw Error('No badge chosen. If yours was not in the list, check the steps below.');throw e}
 dev.ongattserverdisconnected=()=>{if(dev===chosen&&ready){offline();linkSay('The badge disconnected.')}}
 try{linkSay('Connecting…');const gatt=await dev.gatt.connect()
 let service;try{service=await gatt.getPrimaryService(uuid(1))}catch(e){if(e.name!=='NotFoundError')throw e
  dev.gatt.disconnect();stage='waiting';firmware();openPane();throw Error('This badge is part-way through an update. Choose Continue update to finish it.')}
 dataWriteSize=notify=160
 tx=await service.getCharacteristic(uuid(2));const rx=await service.getCharacteristic(uuid(3))
 rx.oncharacteristicvaluechanged=receive;await rx.startNotifications();ready=true;await setClock();await refresh()
 linkSay('');say();note('Connected.')
 }catch(e){dev.gatt.disconnect();offline();throw e}
})
$('bye').onclick=()=>run(async()=>{
 const d=dev,over=new Promise(r=>d.addEventListener?.('gattserverdisconnected',r,{once:true}))
 // Some systems keep the link open after the page lets go, which hides the badge from everything else. Ask it to hang up.
 dev=null
 if(info?.api>=3)try{await ob(OB.bye,bytes(0x55),1500);await Promise.race([over,sleep(700)])}catch{}
 d.gatt.disconnect();offline();linkSay('');note('Disconnected.')})
setInterval(async()=>{if(!ready||busy||!info||document.hidden)return
 const was=info.seq;try{await readInfo();if(busy||!ready)return;if(info.seq!==was)await readList();render()}catch{}},15000)

/* ---------- Settings pane ---------- */
function openPane(){if(!$('pane').open)$('pane').showModal()}
$('paneBtn').onclick=openPane;$('newBtn').onclick=()=>{openPane();$('firmware').scrollIntoView();$('fw').focus()}
$('paneX').onclick=()=>$('pane').close()
$('pane').onclick=e=>{if(e.target===$('pane'))$('pane').close()}

/* ---------- Sending ---------- */
function check(code,want){if(code!==want)throw Error(({1:'Transfer refused. Check storage on the badge.',4:'Unplug the charger and retry.',5:'There is no free space in one piece for this file. Delete something first.'})[code]||'Unexpected status '+code)}
async function upload(d,progress){
 const data=join(be(d.media.length),d.media)
 check(await request(31,2,join(be(5538),bytes(d.kind,8,0,0,0),be(data.length),be(0))),1000)
 for(let i=0,s=1;i<data.length;i+=466,s++){
  const p=join(be(s).slice(2),data.slice(i,i+466));let ack
  for(let r=0;r<4;r++){ack=await request(31,1,join(p,be(sum(p))));if(ack!==999+s)break}
  check(ack,1000+s);progress(Math.min(data.length,i+466))
 }
 check(await request(31,3,be(sum(data))),2)
}
const spell=s=>s<60?Math.ceil(s/5)*5+' seconds':s<=90?'1 minute':Math.ceil(s/60)+' minutes'
$('send').onclick=()=>run(async()=>{
 const list=drafts.filter(d=>d.media),all=list.reduce((n,d)=>n+d.media.length,0),t0=Date.now();let done=0,sent=0,shown=0
 locked=true;update();$('bar2').value=0
 try{for(const d of list){
  const head=list.length>1?'Sending '+(sent+1)+' of '+list.length+'…':'Sending…'
  openDraft(d);say(head+' Keep this tab open.');shown=Date.now()
  await upload(d,n=>{const at=(done+n)/all,now=Date.now();$('bar2').value=Math.min(.99,at)
   if(now-t0>3000&&now-shown>1000){shown=now;say(head+' About '+spell((now-t0)/1000*(1-at)/at)+' left. Keep this tab open.')}})
  done+=d.media.length;sent++;keep('t:'+d.media.length+'-'+crc32(d.media.slice(-64)),d.cover)
  dropDraft(d)
  try{await sleep(150);await refresh()}catch{dev?.gatt.disconnect();offline();throw Error('Sent. Connect again to see the gallery.')}
 }
 $('bar2').value=0;say(sent>1?'All '+sent+' saved to the badge.':'Saved to the badge.')
 }catch(e){$('bar2').value=0;throw Error((list.length>1&&sent<list.length?sent+' of '+list.length+' sent. ':'')+e.message)}
 finally{locked=false}
},say)

update()
if(!navigator.bluetooth)linkSay('This browser cannot reach the badge. Open this page in Chrome or Edge.')
