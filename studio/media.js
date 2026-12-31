/* Turns pictures, GIFs and videos into files for the badge.
 * Every chosen file is a draft with its own crop, trim and quality. Drafts are
 * converted one at a time in the background, the open one first. */
const LIMIT=548*1024, MAX_FRAMES=200, MIN_CLIP=.3, MAX_RAW=16*1024*1024
const sector=n=>Math.ceil(n/4096)*4096, kib=n=>Math.round(n/1024)+' KB'
const secs=t=>Math.floor(t/60)+':'+(t%60).toFixed(1).padStart(4,'0'), clipFps=d=>d.fps||10
const isVideo=f=>/^video\//.test(f.type)||/\.(mp4|m4v|mov|webm|mkv)$/i.test(f.name), isGif=f=>f.type==='image/gif'||/\.gif$/i.test(f.name)
const ctx=$('screenView').getContext('2d'), wctx=Object.assign(document.createElement('canvas'),{width:240,height:240}).getContext('2d')
let drafts=[], cur=null, locked=false, lastQ=60

/* ---------- File formats ---------- */
function chunk(name,...data){const p=join(...data);return join(tag(name),le(p.length),p,new Uint8Array(p.length%2))}
function avi(frames,period=100000){
 const n=frames.length, max=Math.max(...frames.map(f=>f.length))
 const main=chunk('avih',words(period,Math.ceil(max*1000000/period),0,0,n,0,1,max,240,240,0,0,0,0))
 const stream=chunk('strh',tag('vidsMJPG'),words(0,0,0,period,1000000,0,n,max,-1,0,0,0x00f000f0))
 const fmt=chunk('strf',words(40,240,240,0x180001),tag('MJPG'),words(240*240*3,0,0,0,0))
 return chunk('RIFF',tag('AVI '),chunk('LIST',tag('hdrl'),main,chunk('LIST',tag('strl'),stream,fmt)),chunk('LIST',tag('movi'),...frames.map(f=>chunk('00dc',f))))
}

/* ---------- Crop ----------
 * A square of the source, centred on view.x/y; view.z=1 fills the circle. */
function side(img){return [img.videoWidth||img.displayWidth||img.width,img.videoHeight||img.displayHeight||img.height]}
function draw(img,c,v){
 const [w,h]=side(img),s=Math.min(w,h)/v.z,at=(c,n)=>s>=n?(n-s)/2:Math.min(n-s,Math.max(0,c*n-s/2)),x=at(v.x,w),y=at(v.y,h)
 v.x=(x+s/2)/w;v.y=(y+s/2)/h
 c.fillStyle='#000';c.fillRect(0,0,240,240);c.drawImage(img,x,y,s,s,0,0,240,240)}

/* ---------- Drafts ---------- */
function addFiles(files){
 const fresh=[...files].map(file=>({file,video:isVideo(file),kind:isVideo(file)||isGif(file)?1:2,view:{z:1,x:.5,y:.5},q:lastQ,fps:0,
  clip:null,ver:0,dirty:true,media:null,cover:null,frames:null,period:0,text:'',error:'',still:null,thumb:'',v:null}))
 if(locked||!ready||!fresh.length)return
 drafts.push(...fresh);openDraft(fresh[0]);prepare()
}
function openDraft(d){
 if(d===cur)return
 stopPlay();const old=cur;cur=d;if(old)release(old)
 ctx.fillStyle='#0a0d1c';ctx.fillRect(0,0,240,240)
 if(d){
  $('quality').value=d.q;$('value').textContent=d.q+'%';$('rate').value=d.fps;zoomer()
  if(d.still)draw(d.still,ctx,d.view)
  if(d.video&&!d.dirty&&!d.error)openVideo(d).then(()=>placeClip()).catch(()=>{})
  if(d.media)play(d)
  placeClip()
 }
 say();update()
}
function dropDraft(d){
 const i=drafts.indexOf(d);if(i<0)return
 drafts.splice(i,1);d.ver++
 if(d===cur)openDraft(drafts[i]||drafts[i-1]||null)
 release(d);if(d.thumb)URL.revokeObjectURL(d.thumb);d.still?.close();say();update()
}
/* Videos hold a decoder and many frames, so only the open draft keeps them. */
function release(d){
 if(d.v){d.v.removeAttribute('src');d.v.load();URL.revokeObjectURL(d.url)}
 d.v=d.opening=null;d.shots?.list.forEach(b=>b.close());d.shots=null
}
/* Something about the draft changed: convert it again. */
function touch(d,wait=350){if(!d)return;d.ver++;d.dirty=true;d.media=d.frames=null;d.error='';if(d===cur)stopPlay();say();update();prepare(wait)}
function zoomer(){
 $('zoomRow').hidden=!cur?.still;$('screenView').className=cur?.still?'crop':'';if(!cur?.still)return
 const [w,h]=side(cur.still);$('zoom').min=(Math.min(w,h)/Math.max(w,h)).toFixed(2);$('zoom').value=cur.view.z
}

/* ---------- Preview of an animation ---------- */
let playing=null
function stopPlay(){if(playing){clearInterval(playing.timer);playing.cache.forEach(b=>b.close());playing=null}}
async function play(d){
 stopPlay();if(!d.frames)return
 const p=playing={timer:0,cache:new Map()},frames=d.frames;let i=0
 for(const f of new Set(frames)){const b=await createImageBitmap(new Blob([f],{type:'image/jpeg'}));if(playing!==p){b.close();return}p.cache.set(f,b)}
 const tick=()=>ctx.drawImage(p.cache.get(frames[i++%frames.length]),0,0,240,240)
 tick();if(d.kind===1)p.timer=setInterval(tick,d.period/1000)
}

/* ---------- Video ----------
 * Frames are read by seeking, kept at a size that still allows zooming, and
 * reused until the trim or the frame rate changes. */
function on(v,ok,ms=15000){return new Promise((res,rej)=>{const end=f=>x=>{clearTimeout(t);v.removeEventListener(ok,y);v.removeEventListener('error',n);f(x)},y=end(res),n=end(()=>rej(Error('This browser cannot open that video. Try an MP4 (H.264) copy.'))),t=setTimeout(n,ms);v.addEventListener(ok,y);v.addEventListener('error',n)})}
function seek(d,t){const v=d.v,p=(d.seeking||Promise.resolve()).then(async()=>{const w=on(v,'seeked');v.currentTime=Math.min(t,Math.max(0,v.duration-.001));await w});d.seeking=p.catch(()=>{});return p}
function openVideo(d){return d.opening||=(async()=>{
 const v=document.createElement('video'),url=URL.createObjectURL(d.file);v.muted=true;v.playsInline=true;v.preload='auto'
 d.v=v;d.url=url;d.seeking=null
 try{const w=on(v,'loadeddata');v.src=url;await w
  if(!isFinite(v.duration)){const s=on(v,'seeked');v.currentTime=1e7;await s}      // recordings without a length
  if(!v.videoWidth||!isFinite(v.duration)||!(v.duration>0))throw Error('That file has no picture to show.')
 }catch(e){if(d.v===v)release(d);throw e}
 d.clip||={dur:v.duration,a:0,b:Math.min(v.duration,5)};fixClip(d)
 if(!d.strip){
  const c=Object.assign(document.createElement('canvas'),{width:640,height:104}),x=c.getContext('2d'),n=10,W=c.width/n,H=c.height
  for(let i=0;i<n&&d.v===v;i++){await seek(d,(i+.5)/n*v.duration);const [w,h]=side(v),k=Math.max(W/w,H/h);x.save();x.beginPath();x.rect(i*W,0,W,H);x.clip();x.drawImage(v,i*W+(W-w*k)/2,(H-h*k)/2,w*k,h*k);x.restore()}
  if(d.v!==v)throw Object.assign(Error('Stopped'),{quiet:true})
  d.strip=c
 }
 placeClip()
})()}
function fixClip(d,hold='a'){const c=d.clip,max=Math.min(c.dur,MAX_FRAMES/clipFps(d)),min=Math.min(MIN_CLIP,c.dur),len=Math.min(max,Math.max(min,c.b-c.a))
 if(hold==='a'){c.a=Math.min(Math.max(0,c.a),c.dur-len);c.b=c.a+len}else{c.b=Math.max(Math.min(c.dur,c.b),len);c.a=c.b-len}}
function placeClip(){
 $('clip').hidden=!cur?.clip||!cur.strip;if($('clip').hidden)return
 const {a,b,dur}=cur.clip,pc=t=>100*t/dur+'%',x=$('strip').firstElementChild.getContext('2d')
 x.drawImage(cur.strip,0,0);$('win').style.left=pc(a);$('win').style.right=100-100*b/dur+'%'
 for(const [id,t] of [['h0',a],['h1',b]]){const h=$(id);h.ariaValueMin=0;h.ariaValueMax=dur.toFixed(1);h.ariaValueNow=t.toFixed(1);h.ariaValueText=secs(t)}
 $('clipText').textContent=secs(a)+' to '+secs(b)+', '+(b-a).toFixed(1)+' of '+dur.toFixed(1)+' seconds. No sound.'}
let peekAt=null
async function peek(t){const idle=peekAt===null;peekAt=t;if(!idle)return;const d=cur
 try{while(peekAt!==null&&cur===d&&d.v){const at=peekAt;await seek(d,at);if(cur===d&&d.v)draw(d.v,ctx,d.view);if(peekAt===at)peekAt=null}}catch{}finally{peekAt=null}}
/* what: a = start handle, b = end handle, m = whole window. A handle at the longest allowed length pulls the other along. */
function trim(what,t){const d=cur,c=d?.clip;if(!c||locked)return
 const len=c.b-c.a,min=Math.min(MIN_CLIP,c.dur)
 if(what==='m'){c.a=t;c.b=t+len;fixClip(d)}
 else if(what==='a'){c.a=Math.max(0,Math.min(t,c.dur-min));c.b=Math.max(c.b,c.a+min);fixClip(d,'a')}
 else{c.b=Math.min(c.dur,Math.max(t,min));c.a=Math.min(c.a,c.b-min);fixClip(d,'b')}
 placeClip();touch(d);peek(what==='b'?c.b-.05:c.a)}
async function readClip(d,ver){
 const {a,b}=d.clip,fps=clipFps(d),n=Math.max(1,Math.round((b-a)*fps)),key=[a,b,fps].join()
 if(d.shots?.key===key)return
 const [w,h]=side(d.v),k=Math.min(1,360/Math.min(w,h),960/Math.max(w,h)),list=[]
 try{for(let i=0;i<n;i++){await seek(d,a+(i+.01)/fps);stopIf(d,ver)
  list.push(await createImageBitmap(d.v,{resizeWidth:Math.max(1,Math.round(w*k)),resizeHeight:Math.max(1,Math.round(h*k)),resizeQuality:'medium'}))
  stopIf(d,ver);if(d===cur)say('Reading the video… '+Math.round(100*(i+1)/n)+'%')}
 }catch(e){list.forEach(b=>b.close());throw e}
 d.shots?.list.forEach(b=>b.close());d.shots={key,list}
}

/* ---------- Converting ---------- */
/* Give up when the draft changed, was removed, or the open draft needs the converter. */
function stopIf(d,ver){if(d.ver!==ver||d!==cur&&cur?.dirty)throw Object.assign(Error('Stopped'),{quiet:true})}
async function encode(d,ver){
 if(d===cur)say('Preparing…')
 let decoder,total=0,elapsed=0,next=0
 try{
 if(d.video){await openVideo(d);stopIf(d,ver);fixClip(d);await readClip(d,ver)}
 else if(d.kind===1){if(!window.ImageDecoder)throw Error('GIFs need Chrome or Edge.')
  decoder=new ImageDecoder({data:await d.file.arrayBuffer(),type:'image/gif'});await decoder.tracks.ready}
 const count=d.video?d.shots.list.length:decoder?decoder.tracks.selectedTrack.frameCount:1, v={...d.view}
 // Keep exact GIF delays whenever a single AVI frame interval can express them.
 // A 500 ms hold should cost one JPEG at 2 fps, not five copies at 10 fps.
 const runs=[],frames=[]
 for(let i=0;i<count;i++){
  let img;try{img=d.video?d.shots.list[i]:decoder?(await decoder.decode({frameIndex:i})).image:await createImageBitmap(d.file)}catch{throw Error('This browser cannot open that file.')}
  const delay=d.video?Math.round(1000000/clipFps(d)):img.duration||100000
  stopIf(d,ver)
  if(i===0&&(d.video||!d.still)){d.still?.close();d.still=await createImageBitmap(img)}
  if(i===0&&d===cur){zoomer();draw(img,ctx,{...v})}
  draw(img,wctx,v);if(!d.video)img.close()
  const blob=await new Promise(r=>wctx.canvas.toBlob(r,'image/jpeg',d.q/100))
  if(!blob)throw Error('Could not convert this file.')
  const frame=new Uint8Array(await blob.arrayBuffer()),last=runs.at(-1);stopIf(d,ver)
  if(last&&same(last.frame,frame))last.delay+=delay
  else{runs.push({frame,delay});total+=frame.length}
  if(total>MAX_RAW)throw Error('Clip too long. Trim it first.')
 }
 const gcd=(a,b)=>b?gcd(b,a%b):a, common=runs.reduce((t,r)=>gcd(t,r.delay),0)
 let period=100000
 if(d.kind===1&&d.fps)period=Math.round(1000000/d.fps)
 else if(d.kind===1&&common>=100000){
  period=common
  if(period>1000000){period=1000000;while(period>100000&&common%period)period-=1000}
 }
 total=0
 for(const {frame,delay} of runs)for(elapsed+=delay;next<elapsed;next+=period){
  frames.push(frame);total+=frame.length
  if(total>MAX_RAW)throw Error('Clip too long. Trim it first.')
 }
 stopIf(d,ver)
 d.media=d.kind===1?avi(frames,period):frames[0];d.cover=frames[0];d.period=period;d.frames=frames
 d.text=(d.kind===1?frames.length+' frames at '+Number((1000000/period).toFixed(2))+' a second. ':'')+'Takes '+kib(sector(d.media.length))+' on the badge.'
 if(d.thumb)URL.revokeObjectURL(d.thumb);d.thumb=URL.createObjectURL(new Blob([d.cover],{type:'image/jpeg'}))
 if(d===cur)play(d)
 }finally{decoder?.close();if(d!==cur)release(d)}
}
let converting=false,prepTimer
function prepare(wait=0){clearTimeout(prepTimer);prepTimer=setTimeout(convertAll,wait)}
async function convertAll(){
 if(converting)return;converting=true
 try{for(let d;(d=cur?.dirty?cur:drafts.find(x=>x.dirty));){
  let ver=d.ver
  try{await encode(d,ver);if(d.ver===ver)d.dirty=false}
  catch(e){
   if(!e.quiet&&d.ver===ver){d.error=e.message;d.dirty=false;if(d===cur){placeClip();zoomer()}}
   while(d.ver!==ver){ver=d.ver;await sleep(250)}   // still being dragged
  }
  say();update()
 }}finally{converting=false}
}
const settled=async()=>{while(converting||drafts.some(d=>d.dirty))await sleep(40)}

/* ---------- Does it all fit? ---------- */
const room=()=>ready?free:LIMIT, size=d=>sector(d.media.length)
function plan(){
 const good=drafts.filter(d=>d.media), need=good.reduce((n,d)=>n+size(d),0), big=good.filter(d=>size(d)>(info&&info.count>=info.max?LIMIT:room()))
 return {good,need,big,wait:drafts.some(d=>d.dirty),over:!!info&&need>info.free,slots:info?info.max-info.count:99}
}
/* What to tell the user when nothing else is going on. */
function advice(){
 if(!cur)return ''
 const p=plan(),n=p.good.length
 if(cur.error)return cur.error
 if(p.wait)return cur.dirty?'Preparing…':'Preparing the other files…'
 if(!n)return ''
 if(p.slots<1)return 'The gallery is full. Delete something first.'
 if(n>p.slots)return 'The badge has room for '+p.slots+' more. Remove some of these, or delete from the gallery.'
 if(p.big.length)return (n>1?p.big[0].file.name+' is too large. ':'Too large. ')+(ready?'The biggest single file that fits now is '+kib(free)+'.':'The badge holds '+kib(LIMIT)+' in one file at most.')
 if(p.over)return 'Together these take '+kib(p.need)+', and '+kib(info.free)+' is free.'
 if(!ready)return 'Connect your badge to send.'
 if(info?.api>=4)return drafts.length>n?'Ready to send. Files that could not be opened are skipped.':'Ready to send.'
 return 'Unplug the charger before sending.'
}
/* Lower the quality first, then shorten videos. */
async function shrink(){
 for(let i=0;i<8;i++){
  const p=plan(),set=p.big.length?p.big:p.over?p.good:[];if(!set.length)return
  const k=p.big.length?0:info.free/p.need
  let changed=false
  for(const d of set){
   if(d.q>35)d.q=Math.max(35,d.q-20)
   else if(d.clip&&d.clip.b-d.clip.a>MIN_CLIP){d.clip.b=d.clip.a+(d.clip.b-d.clip.a)*(k||room()/d.media.length)*.94;fixClip(d)}
   else if(d.q>15)d.q=15
   else continue
   changed=true;touch(d,0)
  }
  if(!changed)return
  if(cur){$('quality').value=cur.q;$('value').textContent=cur.q+'%';placeClip()}
  await settled()
 }
}
